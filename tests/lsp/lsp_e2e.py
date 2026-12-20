#!/usr/bin/env python3
"""End-to-end test of takt_lsp over stdio, the way Helix talks to it.

    python3 tests/lsp/lsp_e2e.py build/release/takt_lsp
"""

import json
import subprocess
import sys

URI = "file:///song.takt"
VALID = "// keep this comment\ntitle:   Song\n|C4/4   D4/4 E4/4 F4/4|]\n"
INVALID = "title: Song\n| C4/3 |]\n"


class Client:
    def __init__(self, exe):
        self.proc = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.next_id = 1
        self.notifications = []

    def send(self, msg):
        body = json.dumps(msg).encode()
        self.proc.stdin.write(b"Content-Length: %d\r\n\r\n" % len(body) + body)
        self.proc.stdin.flush()

    def receive(self):
        headers = {}
        while True:
            line = self.proc.stdout.readline().decode()
            if not line:
                raise RuntimeError("server closed the connection")
            if line in ("\r\n", "\n"):
                break
            key, value = line.split(":", 1)
            headers[key.strip().lower()] = value.strip()
        return json.loads(self.proc.stdout.read(int(headers["content-length"])))

    def notify(self, method, params):
        self.send({"jsonrpc": "2.0", "method": method, "params": params})

    def request(self, method, params):
        request_id = self.next_id
        self.next_id += 1
        self.send({"jsonrpc": "2.0", "id": request_id, "method": method, "params": params})
        while True:
            msg = self.receive()
            if msg.get("id") == request_id:
                return msg.get("result")
            self.notifications.append(msg)

    def wait_for_diagnostics(self):
        while True:
            for i, msg in enumerate(self.notifications):
                if msg.get("method") == "textDocument/publishDiagnostics":
                    return self.notifications.pop(i)["params"]["diagnostics"]
            self.notifications.append(self.receive())


def main():
    client = Client(sys.argv[1])
    doc = {"uri": URI}

    caps = client.request("initialize", {})
    assert caps["serverInfo"]["name"] == "takt_lsp", caps
    for cap in ("hoverProvider", "completionProvider", "documentFormattingProvider", "semanticTokensProvider"):
        assert cap in caps["capabilities"], cap
    client.notify("initialized", {})

    client.notify("textDocument/didOpen", {"textDocument": {**doc, "languageId": "takt", "version": 1, "text": VALID}})
    assert client.wait_for_diagnostics() == [], "valid document has no diagnostics"

    hover = client.request("textDocument/hover", {"textDocument": doc, "position": {"line": 2, "character": 2}})
    assert hover and "C4" in hover["contents"]["value"], hover

    completion = client.request("textDocument/completion", {"textDocument": doc, "position": {"line": 1, "character": 0}})
    assert any(item["label"].startswith("title") for item in completion), completion

    edits = client.request("textDocument/formatting", {"textDocument": doc, "options": {"tabSize": 4}})
    assert len(edits) == 1, edits
    assert edits[0]["newText"] == "// keep this comment\ntitle: Song\n\n| C4/4 D4/4 E4/4 F4/4 |]\n", edits

    tokens = client.request("textDocument/semanticTokens/full", {"textDocument": doc})
    assert len(tokens["data"]) % 5 == 0 and tokens["data"], tokens

    symbols = client.request("textDocument/documentSymbol", {"textDocument": doc})
    assert any(s["name"] == "Song" for s in symbols), symbols

    client.notify("textDocument/didChange",
                  {"textDocument": {**doc, "version": 2}, "contentChanges": [{"text": INVALID}]})
    diagnostics = [d for d in client.wait_for_diagnostics() if d["severity"] == 1]  # errors only
    assert len(diagnostics) == 1, diagnostics
    assert diagnostics[0]["range"]["start"] == {"line": 1, "character": 4}, diagnostics
    assert "unsupported duration" in diagnostics[0]["message"], diagnostics
    assert client.request("textDocument/formatting", {"textDocument": doc, "options": {}}) == [], \
        "invalid documents are never formatted"

    client.notify("textDocument/didClose", {"textDocument": doc})
    assert client.wait_for_diagnostics() == [], "closing clears diagnostics"

    assert client.request("shutdown", None) is None
    client.notify("exit", None)
    assert client.proc.wait(timeout=10) == 0, "clean exit after shutdown"
    print("LSP end-to-end test passed")


if __name__ == "__main__":
    main()
