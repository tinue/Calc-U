"""The DAP client of the smoke tests (tools/dap_smoke.py) and of each
product's scenarios (products/<product>/tools/dap_scenarios.py): the wire,
requests and events, and the checks they count.

Stdlib only.
"""

import json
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
        seq = self.send(command, **arguments)
        while True:
            msg = self._read_message()
            if msg["type"] == "event":
                self.events.append(msg)
            elif msg["type"] == "response" and msg["request_seq"] == seq:
                if not msg["success"]:
                    raise RuntimeError(f"{command} failed: {msg.get('message')}")
                return msg.get("body", {})
            elif msg["type"] == "response":
                self.responses[msg["request_seq"]] = msg   # one sent without waiting (send())

    def response(self, seq):
        """The response to a request sent with send(), when it comes."""
        while seq not in self.responses:
            msg = self._read_message()
            if msg["type"] == "event":
                self.events.append(msg)
            elif msg["type"] == "response":
                self.responses[msg["request_seq"]] = msg
        return self.responses.pop(seq)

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
