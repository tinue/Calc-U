"""The DAP client of the smoke tests (tools/dap_smoke.py) and of each
product's scenarios (products/<product>/tools/dap_scenarios.py): the wire,
requests and events, and the checks they count.

Stdlib only.
"""

import json
import os
import socket
import time


class Dap:
    def __init__(self, port, timeout=10.0):
        deadline = time.time() + timeout
        while True:
            try:
                self.sock = socket.create_connection(("127.0.0.1", port), timeout=2.0)
                break
            except OSError:
                if time.time() > deadline:
                    raise
                time.sleep(0.25)
        self.sock.settimeout(timeout)
        self.buf = b""
        self.seq = 1
        self.events = []
        self.responses = {}

    def _read_message(self):
        while b"\r\n\r\n" not in self.buf:
            chunk = self.sock.recv(65536)
            if not chunk:
                raise ConnectionError("server closed the connection")
            self.buf += chunk
        header, _, rest = self.buf.partition(b"\r\n\r\n")
        length = int([l for l in header.split(b"\r\n") if l.lower().startswith(b"content-length:")][0].split(b":")[1])
        while len(rest) < length:
            rest += self.sock.recv(65536)
        self.buf = rest[length:]
        return json.loads(rest[:length])

    def send(self, command, /, **arguments):
        """Sends a request without waiting for its response; returns its seq."""
        seq = self.seq
        self.seq += 1
        body = json.dumps({"seq": seq, "type": "request", "command": command, "arguments": arguments}).encode()
        self.sock.sendall(b"Content-Length: %d\r\n\r\n" % len(body) + body)
        return seq

    def request(self, command, /, **arguments):
        msg = self.response(self.send(command, **arguments))
        if not msg["success"]:
            raise RuntimeError(f"{command} failed: {msg.get('message')}")
        return msg.get("body", {})

    def response(self, seq):
        """The response to a request sent with send(), when it comes."""
        while seq not in self.responses:
            msg = self._read_message()
            if msg["type"] == "event":
                self.events.append(msg)
            elif msg["type"] == "response":
                self.responses[msg["request_seq"]] = msg
        return self.responses.pop(seq)

    def _print_display(self):
        """What the calculator shows, for a test that waits in vain (a program that never started, an ERROR)."""
        hello = next((e["event"] for e in self.events if e["event"].endswith("/hello")), None)
        if hello:
            try:
                self.sock.settimeout(5)
                print("       display:", self.request(hello.split("/")[0] + "/display-text"))
            except Exception as e:
                print("       display:", e)

    def wait_event(self, name, timeout=10.0, match=None):
        deadline = time.time() + timeout
        while True:
            for i, e in enumerate(self.events):
                if e["event"] == "output":
                    print("       |", e["body"]["output"].rstrip())
                    self.events.pop(i)
                    break
            for i, e in enumerate(self.events):
                if e["event"] == name and (match is None or match(e.get("body", {}))):
                    return self.events.pop(i).get("body", {})
            if time.time() > deadline:
                self._print_display()
                raise TimeoutError(f"no '{name}' event within {timeout}s (have: {[e['event'] for e in self.events]})")
            self.sock.settimeout(max(0.1, deadline - time.time()))
            try:
                self.events.append(self._read_message())
            except socket.timeout:
                pass


def check(cond, what):
    print(("  ok   " if cond else "  FAIL ") + what)
    if not cond:
        check.failures += 1


check.failures = 0


def top_frame(dap, tid):
    return dap.request("stackTrace", threadId=tid, startFrame=0, levels=1)["stackFrames"][0]


def named(scenario, failures):
    print(f"dap_{scenario}: " + ("passed" if failures == 0 else f"{failures} failed"))


def begin(port, adapter_id):
    """A connection that is initialized: the start of each scenario."""
    dap = Dap(port)
    dap.request("initialize", adapterID=adapter_id)
    dap.wait_event("initialized")
    return dap


def end(dap):
    dap.request("disconnect")
    dap.sock.close()


def vscode_session(port, product, request, name, configuration, source, line, stop_line, next_line, register):
    """VS Code debugs a program: the requests in the order VS Code sends
    them for a launch configuration of the product's extension
    (initialize, attach or launch, setBreakpoints, setFunctionBreakpoints,
    setExceptionBreakpoints, configurationDone; threads, stackTrace,
    scopes, variables at each stop; next; continue; disconnect).

    `configuration` holds the configuration's own keys; `source` is the
    program's source, with a breakpoint on `line` that the server puts on
    `stop_line`, where the run stops; `next` goes on to `next_line`.
    `register` (name, value prefix) is a register read at the stop.
    """
    print("VS Code session:")
    dap = Dap(port)
    caps = dap.request("initialize", clientID="vscode", clientName="Visual Studio Code", adapterID=product,
                       pathFormat="path", linesStartAt1=True, columnsStartAt1=True, supportsVariableType=True,
                       supportsVariablePaging=True, supportsRunInTerminalRequest=True, locale="en",
                       supportsProgressReporting=True, supportsInvalidatedEvent=True, supportsMemoryReferences=True,
                       supportsMemoryEvent=True)
    check(caps.get("supportsConfigurationDoneRequest") and caps.get("supportsRestartRequest"), "initialize: capabilities")
    dap.wait_event("initialized")
    # VS Code sends the configuration with its own keys besides ours; the
    # extension adds the user's ROM listings and symbols (here none).
    seq = dap.send(request, type=product, request=request, name=name, __sessionId="x",
                   **configuration, listings=[], symbols=[])
    # The breakpoints follow at once, before the attach or launch is answered.
    source_arg = {"name": os.path.basename(source), "path": source}
    bps = dap.request("setBreakpoints", source=source_arg, lines=[line], breakpoints=[{"line": line}],
                      sourceModified=False)["breakpoints"]
    dap.request("setFunctionBreakpoints", breakpoints=[])
    dap.request("setExceptionBreakpoints", filters=[])
    answered = dap.response(seq)
    check(answered["success"], f"{request} answered ({answered.get('message')})")
    check(bps and bps[0]["verified"] and bps[0]["line"] == stop_line, f"breakpoint {line} -> {bps and bps[0].get('line')}")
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
    check(stop.get("reason") == "breakpoint" and top.get("line") == stop_line and top.get("source", {}).get("path") == source,
          f"stopped at the breakpoint: {stop.get('reason')} {top.get('source', {}).get('name')}:{top.get('line')}")
    reg_name, prefix = register
    value = next((v["value"] for v in regs if v["name"] == reg_name), None)
    check(len(threads) == 1 and value is not None and value.startswith(prefix),
          f"threads and registers read: {reg_name} = {value}")
    dap.request("next", threadId=tid)
    dap.wait_event("stopped")
    _, top, _ = look()
    check(top.get("line") == next_line, f"next: line {top.get('line')}")
    dap.request("setBreakpoints", source=source_arg, lines=[], breakpoints=[])
    dap.request("continue", threadId=tid)
    time.sleep(0.5)
    dap.request("pause", threadId=tid)
    check(dap.wait_event("stopped").get("reason") == "pause", "continue, then pause")
    dap.request("disconnect", restart=False, terminateDebuggee=False)
    dap.sock.close()
