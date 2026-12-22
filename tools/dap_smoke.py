#!/usr/bin/env python3
"""DAP smoke test for a product's debug server.

Connects to a running app (started with `--dap <port>`, or with the debug
server enabled in Settings) or to the harness, attaches, and drives the
requests VS Code uses: threads, pause, stackTrace/scopes/variables,
disassemble, readMemory, evaluate, instruction breakpoints, stepping,
continue, disconnect; then the product's scenarios
(PRODUCTS below).

Stdlib only:  uv run tools/dap_smoke.py --product c1600|c1403 [--port N] [--app PATH | --harness PATH]
With --app the script starts the app itself (with --dap), with --harness
the harness `calcu --product <product> serve --dap <port>` (no window), and
quits it through the <product>/quit request.
"""

import argparse
import base64
import importlib.util
import os
import subprocess
import sys
import tempfile
import time

from dap_client import Dap, check, named

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# The harness names with a DAP server: their product's folder and their
# scenarios in it (c1403: Calc-U-1600 started with the PC-1403H).
PRODUCTS = {"c1600": ("calc-u-1600", "tools"), "c1403": ("calc-u-1600", "sc61860/tools")}


def scenarios_of(product):
    path = os.path.join(ROOT, "products", *PRODUCTS[product], "dap_scenarios.py")
    spec = importlib.util.spec_from_file_location("dap_scenarios", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main_run(port, product, stack_frames, model):
    dap = Dap(port, timeout=20.0)
    caps = dap.request("initialize", adapterID=product, linesStartAt1=True, columnsStartAt1=True)
    check(caps.get("supportsInstructionBreakpoints"), "initialize: capabilities")
    dap.wait_event("initialized")
    dap.request("attach", stopOnEntry=True, model=model)
    dap.request("configurationDone")
    stop = dap.wait_event("stopped")
    check(stop.get("reason") == "entry", f"stopOnEntry -> stopped ({stop.get('reason')})")

    threads = dap.request("threads")["threads"]
    check(len(threads) >= 1, f"threads: {[t['name'] for t in threads]}")
    tid = stop["threadId"]

    frames = dap.request("stackTrace", threadId=tid, startFrame=0, levels=25)
    stack = frames["stackFrames"]
    check(len(stack) == stack_frames, f"stackTrace: {len(stack)} frames; top '{stack[0]['name']}'")
    pc_ref = stack[0]["instructionPointerReference"]
    scopes = dap.request("scopes", frameId=stack[0]["id"])["scopes"]
    regs = dap.request("variables", variablesReference=scopes[0]["variablesReference"])["variables"]
    check(len(regs) >= 8, "registers: " + ", ".join(f"{v['name']}={v['value']}" for v in regs[:6]))
    flags = [v for v in regs if v["name"] == "Flags"]
    if flags:
        bits = dap.request("variables", variablesReference=flags[0]["variablesReference"])["variables"]
        check(len(bits) >= 4, "flags: " + " ".join(f"{b['name']}{b['value']}" for b in bits))

    dis = dap.request("disassemble", memoryReference=pc_ref, offset=0, instructionOffset=-4, instructionCount=10)["instructions"]
    # VS Code's disassembly view parses addresses as numbers.
    check(len(dis) == 10 and any(i["address"] == pc_ref for i in dis) and all(int(i["address"], 16) >= 0 for i in dis),
          f"disassemble around {pc_ref}: " + "; ".join(i["instruction"] for i in dis[3:6]))

    mem = dap.request("readMemory", memoryReference=pc_ref, count=16)
    check(len(base64.b64decode(mem["data"])) == 16, f"readMemory 16 bytes at {pc_ref}")

    ev = dap.request("evaluate", expression="1 + 2 * 3", frameId=stack[0]["id"], context="repl")
    check(ev["result"].startswith("0x07"), f"evaluate: {ev['result']}")

    # Step one instruction.
    dap.request("stepIn", threadId=tid, granularity="instruction")
    stop = dap.wait_event("stopped")
    check(stop.get("reason") == "step", "stepIn (instruction)")

    # An instruction breakpoint on something just executed comes back.
    after = dap.request("stackTrace", threadId=tid, startFrame=0, levels=3)["stackFrames"]
    target = after[1]["instructionPointerReference"]
    bps = dap.request("setInstructionBreakpoints", breakpoints=[{"instructionReference": target}])["breakpoints"]
    check(bps and bps[0]["verified"], f"instruction breakpoint at {target}")
    dap.request("continue", threadId=tid)
    try:
        stop = dap.wait_event("stopped", timeout=10)
        check(stop.get("reason") == "breakpoint", f"breakpoint hit ({stop.get('hitBreakpointIds')})")
    except TimeoutError:
        check(False, "breakpoint hit within 10 s")
        dap.request("pause", threadId=tid)
        dap.wait_event("stopped")
    dap.request("setInstructionBreakpoints", breakpoints=[])

    dap.request("continue", threadId=tid)
    time.sleep(0.3)
    dap.request("pause", threadId=tid)
    stop = dap.wait_event("stopped")
    check(stop.get("reason") == "pause", "continue + pause")

    dap.request("disconnect")
    dap.sock.close()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--product", required=True, choices=sorted(PRODUCTS), help="the product's harness name")
    ap.add_argument("--port", type=int, default=32168)
    ap.add_argument("--app", help="start this app binary with --dap <port>, run the product's APP_SCENARIOS and quit it afterwards")
    ap.add_argument("--harness", help="start the harness `calcu --product <product> serve --dap <port>` "
                                      "and quit it afterwards")
    args = ap.parse_args()
    product = scenarios_of(args.product)
    folder = os.path.join(ROOT, "products", PRODUCTS[args.product][0])

    proc = None
    # The app's own home folder for this run: its settings are the defaults,
    # and the user's stay as they are.
    home = tempfile.TemporaryDirectory(prefix="calcu-dap-smoke-", ignore_cleanup_errors=True)
    if args.app:
        env = {k: v for k, v in os.environ.items() if not k.startswith("XDG_")}
        env["HOME"] = env["CFFIXED_USER_HOME"] = home.name
        # -ApplePersistenceIgnoreState: no macOS window restoration for this run.
        proc = subprocess.Popen([args.app, "--dap", str(args.port), "-ApplePersistenceIgnoreState", "YES"], env=env,
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    elif args.harness:
        # No window: emulated time passes while the session has the machine
        # running. Standard input stays open; <product>/quit ends the run.
        proc = subprocess.Popen([args.harness, "--product", args.product, "serve", "--dap", str(args.port)],
                                stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                cwd=folder)
    try:
        main_run(args.port, args.product, product.STACK_FRAMES, product.MODEL)
        named("main", check.failures)
        for scenario in product.APP_SCENARIOS if args.app else product.SCENARIOS:
            before = check.failures
            scenario(args.port)
            named(scenario.__name__, check.failures - before)
        print("done:", "all passed" if check.failures == 0 else f"{check.failures} failed")
    finally:
        if proc:
            # Quit it the normal way (a kill makes macOS offer to restore
            # its windows on the next launch); kill only as a last resort.
            try:
                Dap(args.port, timeout=5).request(f"{args.product}/quit")
                proc.wait(timeout=10)
            except Exception:
                proc.kill()
                proc.wait()
        home.cleanup()
    return 1 if check.failures else 0


if __name__ == "__main__":
    sys.exit(main())
