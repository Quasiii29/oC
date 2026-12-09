#!/usr/bin/env python3
"""Scripted LSP client: starts tools/lsp/occ_lsp.py, opens and edits documents, and checks the
diagnostics it publishes. Usage: test_lsp.py [path/to/occ]"""
import json
import os
import queue
import shutil
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OCC = sys.argv[1] if len(sys.argv) > 1 else str(ROOT / "bin" / ("occ.exe" if os.name == "nt" else "occ"))
TIMEOUT = 60
PASS = 0


class Client:
    def __init__(self):
        self.proc = subprocess.Popen([sys.executable, str(ROOT / "tools" / "lsp" / "occ_lsp.py"), "--occ", OCC],
                                     stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.inbox = queue.Queue()
        self.next_id = 0
        threading.Thread(target=self.read, daemon=True).start()

    def read(self):
        out = self.proc.stdout
        while True:
            length = None
            while True:
                line = out.readline()
                if not line:
                    return
                if not line.strip():
                    break
                name, _, value = line.decode("ascii").partition(":")
                if name.lower() == "content-length":
                    length = int(value)
            self.inbox.put(json.loads(out.read(length)))

    def send(self, msg):
        msg["jsonrpc"] = "2.0"
        body = json.dumps(msg).encode("utf-8")
        self.proc.stdin.write(b"Content-Length: %d\r\n\r\n" % len(body) + body)
        self.proc.stdin.flush()

    def request(self, method, params):
        self.next_id += 1
        self.send({"id": self.next_id, "method": method, "params": params})
        return self.wait(lambda m: m.get("id") == self.next_id, method)["result"]

    def notify(self, method, params):
        self.send({"method": method, "params": params})

    def wait(self, pred, what):
        while True:
            try:
                m = self.inbox.get(timeout=TIMEOUT)
            except queue.Empty:
                sys.exit("FAIL: no %s from the server within %d s" % (what, TIMEOUT))
            if pred(m):
                return m

    def diagnostics(self, uri):
        m = self.wait(lambda m: m.get("method") == "textDocument/publishDiagnostics"
                      and m["params"]["uri"] == uri, "diagnostics for " + uri)
        return m["params"]["diagnostics"]


def check(name, cond, detail):
    global PASS
    if not cond:
        sys.exit("  [FAIL] %s: %s" % (name, detail))
    print("  [PASS] " + name)
    PASS += 1


def main():
    work = Path(tempfile.mkdtemp())
    try:
        run(work)
    finally:
        shutil.rmtree(work, ignore_errors=True)


def run(work):
    d = work / "my project"  # a space: occ refuses such paths, the server must still work
    d.mkdir()
    (d / "lib.oc").write_text("fn twice(a: i32) -> i32 {\n    return a * 2;\n}\nfn broken() {\n    print(w);\n}\n")
    app, uni, user = d / "app.oc", d / "uni.oc", d / "user.oc"
    for p in (app, uni, user):
        p.write_text("fn main() {\n    print(1);\n}\n")

    c = Client()
    caps = c.request("initialize", {"processId": os.getpid(), "rootUri": d.as_uri(), "capabilities": {}})
    check("initialize: full document sync", caps["capabilities"]["textDocumentSync"]["change"] == 1, caps)
    c.notify("initialized", {})

    # An unsaved buffer with an error: reported at the token, with severity, code and source.
    bad = "fn main() {\n    let x: i32 = 1;\n    print(y);\n}\n"
    c.notify("textDocument/didOpen", {"textDocument": {"uri": app.as_uri(), "languageId": "oc", "version": 1, "text": bad}})
    ds = c.diagnostics(app.as_uri())
    check("didOpen: one diagnostic for the unsaved text", len(ds) == 1, ds)
    want = {"start": {"line": 2, "character": 10}, "end": {"line": 2, "character": 11}}
    check("range covers 'y' (3:11)", ds[0]["range"] == want, ds[0])
    check("severity, source, code, message",
          ds[0]["severity"] == 1 and ds[0]["source"] == "occ" and ds[0]["code"].startswith("OC")
          and ds[0]["message"] == "undefined variable 'y'", ds[0])

    # Fixing it clears the diagnostics.
    c.notify("textDocument/didChange", {"textDocument": {"uri": app.as_uri(), "version": 2},
                                        "contentChanges": [{"text": bad.replace("print(y)", "print(x)")}]})
    ds = c.diagnostics(app.as_uri())
    check("didChange to valid text clears them", ds == [], ds)

    # After a burst of edits the diagnostics are those of the last text.
    for v, t in ((3, bad), (4, bad.replace("y", "z")), (5, bad.replace("print(y)", "print(x)"))):
        c.notify("textDocument/didChange", {"textDocument": {"uri": app.as_uri(), "version": v},
                                            "contentChanges": [{"text": t}]})
    ds = c.diagnostics(app.as_uri())
    check("after a burst of edits: the last text's result", ds == [], ds)

    # Columns are UTF-16 code units: the compiler counts bytes, the protocol does not.
    text = 'fn main() {\n    let s: string = "שלום €"; print(s); print(q);\n}\n'
    c.notify("textDocument/didOpen", {"textDocument": {"uri": uni.as_uri(), "languageId": "oc", "version": 1, "text": text}})
    ds = c.diagnostics(uni.as_uri())
    col = text.split("\n")[1].index("q")  # Python str index == UTF-16 units here (no astral chars)
    check("UTF-16 columns after non-ASCII text", len(ds) == 1 and ds[0]["range"]["start"] == {"line": 1, "character": col}, ds)

    # An error in an imported file is published on that file.
    src = 'import "lib.oc";\nfn main() {\n    print(twice(2));\n}\n'
    c.notify("textDocument/didOpen", {"textDocument": {"uri": user.as_uri(), "languageId": "oc", "version": 1, "text": src}})
    lib_uri = (d / "lib.oc").as_uri()
    ds = c.diagnostics(lib_uri)
    check("error in an imported file is shown on that file",
          len(ds) == 1 and ds[0]["range"]["start"] == {"line": 4, "character": 10}, ds)

    # Closing a document clears what it published.
    c.notify("textDocument/didClose", {"textDocument": {"uri": user.as_uri()}})
    ds = c.diagnostics(lib_uri)
    check("didClose clears its diagnostics", ds == [], ds)

    c.request("shutdown", None)
    c.notify("exit", None)
    rc = c.proc.wait(timeout=TIMEOUT)
    check("shutdown + exit: status 0", rc == 0, rc)
    print("%d LSP checks passed" % PASS)


if __name__ == "__main__":
    main()
