"""Calc-U-1403's DAP scenarios for tools/dap_smoke.py (--product c1403):
Build & Load of an sc61 program with its listing (breakpoints, stepping
over and out of a CALL), a ROM bank's listing bound to its bank, the
extension's preset, the model without a preset, All Reset, the display
read-out and a VS Code session as the extension runs it. The programs are
those of tests/fixtures/sc61/ (README.md there).
"""

import os
import time

from dap_client import Dap, check, top_frame

PRODUCT = "c1403"
# The main run's stack at its stop on entry: the current instruction alone.
# The SC61860 target keeps a history only of what ran while it checked
# (breakpoints, watches, a step), and before that stop nothing was checked.
STACK_FRAMES = 1

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FIXTURES = os.path.join(REPO, "tests/fixtures/sc61")
DAPDEMO_ASM = os.path.join(FIXTURES, "dapdemo.asm")
PRESET = os.path.join(FIXTURES, "dap-pc1403h.pc1403h")


def program(after):
    return {"bin": os.path.join(FIXTURES, "dapdemo.bin"), "listing": os.path.join(FIXTURES, "dapdemo.lst"), "after": after}


def begin(port):
    dap = Dap(port)
    dap.request("initialize", adapterID=PRODUCT)
    dap.wait_event("initialized")
    return dap


def end(dap):
    dap.request("disconnect")
    dap.sock.close()


def program_run(port):
    """Build & Load: dapdemo with its listing, stop at its entry, a line breakpoint, next over the CALL, out of SUB."""
    print("program run:")
    dap = begin(port)
    dap.request("attach", preset=PRESET, program=program("stopOnEntry"))
    bps = dap.request("setBreakpoints", source={"path": DAPDEMO_ASM}, breakpoints=[{"line": 22}])["breakpoints"]
    check(bps and bps[0]["verified"] and bps[0]["line"] == 23, f"source breakpoint 22 -> {bps and bps[0].get('line')}")
    dap.request("configurationDone")
    stop = dap.wait_event("stopped", timeout=30)
    top = top_frame(dap, stop["threadId"])
    check(stop.get("reason") == "entry" and top.get("line") == 8 and top.get("source", {}).get("path") == DAPDEMO_ASM,
          f"stopped at the entry: {stop.get('reason')} {top.get('source', {}).get('name')}:{top.get('line')}")
    dap.request("next", threadId=1)
    dap.wait_event("stopped")
    check(top_frame(dap, 1).get("line") == 9, "next: line 9 (CALL SUB)")
    dap.request("stepIn", threadId=1)
    dap.wait_event("stopped")
    check(top_frame(dap, 1).get("line") == 23, f"stepIn: line 23 (SUB), {top_frame(dap, 1).get('line')}")
    dap.request("stepOut", threadId=1)
    stop = dap.wait_event("stopped")
    check(stop.get("reason") == "step" and top_frame(dap, 1).get("line") == 10, "stepOut: line 10, after the CALL")
    ev = dap.request("evaluate", expression="[DATA]", frameId=1000, context="watch")
    check(ev["result"].startswith("0x07"), f"evaluate [DATA] = {ev['result']}")
    dap.request("setBreakpoints", source={"path": DAPDEMO_ASM}, breakpoints=[])
    # Build & Load again (what the extension sends): clean start, load,
    # CALL, stop at the entry; then next over the CALL.
    body = dap.request("c1403/load", **program("stopOnEntry"))
    check(body.get("start") == "0xE030" and body.get("call") == "CALL &E030", f"c1403/load -> {body}")
    stop = dap.wait_event("stopped", timeout=30)
    check(stop.get("reason") == "entry" and top_frame(dap, 1).get("line") == 8, "reloaded and stopped at the entry again")
    for line in (9, 10):
        dap.request("next", threadId=1)
        dap.wait_event("stopped")
    check(top_frame(dap, 1).get("line") == 10, "next over CALL SUB: line 10")
    for bad in ({"after": "foo"}, {"cpu": "lh5801"}, {"address": "E030"}):
        try:
            dap.request("c1403/load", **{**program("none"), **bad})
            check(False, f"{bad} refused")
        except RuntimeError as e:
            check(next(iter(bad)) in str(e), f"{bad} refused: {e}")
    dap.request("continue", threadId=1)
    end(dap)


def bank_run(port):
    """A listing of ROM bank 0A: its breakpoint holds only while bank 0A is in."""
    print("ROM bank run:")
    dap = begin(port)
    rom = os.path.join(FIXTURES, "rom0a.asm")
    dap.request("attach", preset=PRESET, program=program("call"),
                listings=[{"path": os.path.join(FIXTURES, "rom0a.lst"), "bank": "0x0a"}])
    bps = dap.request("setBreakpoints", source={"path": rom}, breakpoints=[{"line": 8}])["breakpoints"]
    check(bps and bps[0]["verified"] and bps[0].get("message") == "Only while bank 0x0a",
          f"breakpoint in bank 0A's listing: {bps and bps[0].get('message')}")
    dap.request("configurationDone")
    stop = dap.wait_event("stopped", timeout=30)
    top = top_frame(dap, stop["threadId"])
    check(stop.get("reason") == "breakpoint" and top.get("source", {}).get("path") == rom and top.get("line") == 8,
          f"stopped in bank 0A's listing: {top.get('source', {}).get('name')}:{top.get('line')}")
    # The caller is the second call (E044), the one with bank 0A in.
    dap.request("stepOut", threadId=1)
    dap.wait_event("stopped")
    check(top_frame(dap, 1).get("line") == 18, f"stepOut: line 18, after the second call ({top_frame(dap, 1).get('line')})")
    dap.request("setBreakpoints", source={"path": rom}, breakpoints=[])
    dap.request("continue", threadId=1)
    end(dap)


def project_run(port):
    """The extension's preset: BASIC moved behind &8830; the attach names the preset and the program."""
    print("extension preset run:")
    dap = begin(port)
    preset = os.path.join(REPO, "vscode/calcu1403-debug/presets/debug-pc1403h.pc1403h")
    dap.request("attach", preset=preset, program=program("stopOnEntry"))
    dap.request("configurationDone")
    stop = dap.wait_event("stopped", timeout=30)
    check(stop.get("reason") == "entry" and top_frame(dap, 1).get("line") == 8, "stopped at the entry")
    dap.request("continue", threadId=1)
    end(dap)


def model_run(port):
    """`model` without a preset: the set-up builds that model."""
    print("model run:")
    dap = begin(port)
    dap.request("attach", model="PC-1403", stopOnEntry=True)
    dap.request("configurationDone")
    dap.wait_event("stopped")
    regs = dap.request("variables", variablesReference=1000 * 4 + 1)["variables"]
    check(any(v["name"] == "PC" for v in regs), "registers read on the PC-1403")
    dap.request("continue", threadId=1)
    end(dap)


def reset_run(port):
    """All Reset & Stop at the reset vector, a few steps, then run on: the machine boots and a breakpoint in its key wait fires."""
    print("All Reset run:")
    dap = begin(port)
    dap.request("attach")
    dap.request("configurationDone")
    dap.request("c1403/reset", kind="allReset", stop=True)
    stop = dap.wait_event("stopped", timeout=30)
    tid = stop["threadId"]
    top = top_frame(dap, tid)
    check(stop.get("reason") == "entry" and top["instructionPointerReference"] == "0x0000",
          f"all reset stops at the vector: {top['name']}")
    for _ in range(5):
        dap.request("stepIn", threadId=tid, granularity="instruction")
        dap.wait_event("stopped")
    frames = dap.request("stackTrace", threadId=tid, startFrame=0, levels=10)["stackFrames"]
    check(len(frames) == 6, f"history after 5 steps: {len(frames) - 1}")
    # ROM code without a listing: frame 0 has a document made on the fly.
    src = top_frame(dap, tid).get("source", {})
    ref = src.get("sourceReference", 0)
    text = dap.request("source", sourceReference=ref).get("content", "") if ref else ""
    check(ref > 0 and "disassembled by" in text, f"frame 0 in ROM has a source: {src.get('name')}")
    # 0EB3 is in the loop that waits for an answer to MEMORY ALL CLEAR O.K.?
    # (seen in the emulator). A pause at some time instead would not do:
    # the harness runs unpaced, and the ROM's auto power-off ends that loop
    # within a fraction of a second of wall time.
    pc = "0x0EB3"
    dap.request("setInstructionBreakpoints", breakpoints=[{"instructionReference": pc}])
    dap.request("continue", threadId=tid)
    try:
        stop = dap.wait_event("stopped", timeout=10)
        check(stop.get("reason") == "breakpoint", f"after the boot, a breakpoint at {pc} hits")
    except TimeoutError:
        check(False, f"breakpoint at {pc} hit within 10 s")
        dap.request("pause", threadId=tid)
        dap.wait_event("stopped")
    dap.request("setInstructionBreakpoints", breakpoints=[])
    dap.request("continue", threadId=tid)
    end(dap)


def display_text_run(port):
    """c1403/display-text: the LCD as text, after a typed MEM (the keys of the harness's `display-text`)."""
    print("Screen run:")
    dap = begin(port)
    dap.request("attach", preset=PRESET, command="MEM")
    dap.request("configurationDone")
    screen = {}
    deadline = time.time() + 15
    while time.time() < deadline:
        screen = dap.request("c1403/display-text")
        if any(row.strip().rstrip(".").isdigit() for row in screen.get("rows", [])):
            break
        time.sleep(0.25)
    check(any(row.strip().rstrip(".").isdigit() for row in screen.get("rows", [])), f"screen rows: {screen.get('rows')}")
    check(screen.get("notText") == 0 and screen.get("on") is True,
          f"notText {screen.get('notText')}, indicators {screen.get('indicators')}")
    end(dap)


def vscode_session(port):
    """VS Code debugs a program: the requests in the order VS Code sends
    them for a launch configuration of the extension."""
    print("VS Code session:")
    dap = Dap(port)
    caps = dap.request("initialize", clientID="vscode", clientName="Visual Studio Code", adapterID=PRODUCT,
                       pathFormat="path", linesStartAt1=True, columnsStartAt1=True, supportsVariableType=True,
                       supportsVariablePaging=True, supportsRunInTerminalRequest=True, locale="en",
                       supportsProgressReporting=True, supportsInvalidatedEvent=True, supportsMemoryReferences=True,
                       supportsMemoryEvent=True)
    check(caps.get("supportsConfigurationDoneRequest") and caps.get("supportsRestartRequest"), "initialize: capabilities")
    dap.wait_event("initialized")
    seq = dap.send("attach", type=PRODUCT, request="attach", name="Debug dapdemo", __sessionId="x",
                   preset=PRESET, program=program("call"), listings=[], symbols=[])
    bps = dap.request("setBreakpoints", source={"name": "dapdemo.asm", "path": DAPDEMO_ASM},
                      lines=[24], breakpoints=[{"line": 24}], sourceModified=False)["breakpoints"]
    dap.request("setFunctionBreakpoints", breakpoints=[])
    dap.request("setExceptionBreakpoints", filters=[])
    attached = dap.response(seq)
    check(attached["success"], f"attach answered ({attached.get('message')})")
    check(bps and bps[0]["verified"] and bps[0]["line"] == 24, f"breakpoint 24 -> {bps and bps[0].get('line')}")
    dap.request("configurationDone")
    stop = dap.wait_event("stopped", timeout=30)
    tid = stop["threadId"]

    def look():
        threads = dap.request("threads")["threads"]
        frames = dap.request("stackTrace", threadId=tid, startFrame=0, levels=20)["stackFrames"]
        scopes = dap.request("scopes", frameId=frames[0]["id"])["scopes"]
        regs = dap.request("variables", variablesReference=scopes[0]["variablesReference"])["variables"]
        return threads, frames[0], regs

    threads, top, regs = look()
    check(stop.get("reason") == "breakpoint" and top.get("line") == 24 and top.get("source", {}).get("path") == DAPDEMO_ASM,
          f"stopped at the breakpoint: {stop.get('reason')} {top.get('source', {}).get('name')}:{top.get('line')}")
    a = [v for v in regs if v["name"] == "A"]
    check(len(threads) == 1 and a and a[0]["value"].startswith("0x06"), f"threads and registers read: A = {a and a[0]['value']}")
    dap.request("next", threadId=tid)
    dap.wait_event("stopped")
    _, top, _ = look()
    check(top.get("line") == 25, f"next: line {top.get('line')}")
    dap.request("setBreakpoints", source={"name": "dapdemo.asm", "path": DAPDEMO_ASM}, lines=[], breakpoints=[])
    dap.request("continue", threadId=tid)
    time.sleep(0.5)
    dap.request("pause", threadId=tid)
    check(dap.wait_event("stopped").get("reason") == "pause", "continue, then pause")
    dap.request("disconnect", restart=False, terminateDebuggee=False)
    dap.sock.close()


# In the order they run, each under its own test name.
SCENARIOS = (program_run, bank_run, project_run, model_run, reset_run, display_text_run, vscode_session)
