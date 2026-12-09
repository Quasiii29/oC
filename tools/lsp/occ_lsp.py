#!/usr/bin/env python3
"""oC language server: the Language Server Protocol over stdio, backed by `occ check`.

Each open .oc document is checked when it is opened, saved, and after a short pause in typing.
Its current text goes to `occ check - --assume-path <name> --diagnostics=json` on stdin, run in
the document's directory, so unsaved edits are checked and imports resolve as they do for
`occ build`. The compiler stops at its first error, so a check shows at most one diagnostic,
possibly in a file the document imports.

Usage: occ_lsp.py [--occ PATH]
The compiler is --occ, else $OCC, else `occ` on PATH, else bin/occ of the checkout this file is in.
"""
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
from pathlib import Path
from urllib.parse import unquote, urlparse

DEBOUNCE = 0.3  # seconds without an edit before a changed document is checked
CHECK_TIMEOUT = 120


def find_occ(argv):
    if "--occ" in argv:
        return argv[argv.index("--occ") + 1]
    if os.environ.get("OCC"):
        return os.environ["OCC"]
    on_path = shutil.which("occ")
    if on_path:
        return on_path
    here = Path(__file__).resolve().parent.parent.parent / "bin"
    return str(here / ("occ.exe" if os.name == "nt" else "occ"))


def uri_to_path(uri):
    path = unquote(urlparse(uri).path)
    if os.name == "nt" and re.match(r"/[A-Za-z]:", path):  # file:///c%3A/dir/x.oc
        path = path[1:]
    return os.path.normpath(path)


def same_file(a, b):
    return os.path.normcase(os.path.abspath(a)) == os.path.normcase(os.path.abspath(b))


def utf16_len(s):
    return len(s.encode("utf-16-le")) // 2


def to_range(line_text, line, byte_col):
    """LSP range (UTF-16 columns) of the token that starts at 1-based byte column byte_col."""
    raw = line_text.encode("utf-8")
    start = max(byte_col - 1, 0)
    end = start
    while end < len(raw) and (raw[end:end + 1].isalnum() or raw[end:end + 1] == b"_"):
        end += 1
    if end == start:
        end = min(start + 1, len(raw))
    a = utf16_len(raw[:start].decode("utf-8", "replace"))
    b = utf16_len(raw[:end].decode("utf-8", "replace"))
    return {"start": {"line": line, "character": a}, "end": {"line": line, "character": max(b, a)}}


def read_message(stream):
    length = None
    while True:
        header = stream.readline()
        if not header:
            return None
        header = header.strip()
        if not header:
            break
        name, _, value = header.decode("ascii", "replace").partition(":")
        if name.strip().lower() == "content-length":
            length = int(value.strip())
    if length is None:
        return {}
    return json.loads(stream.read(length).decode("utf-8"))


class Server:
    def __init__(self, occ, out):
        self.occ = occ
        self.out = out
        self.out_lock = threading.Lock()
        self.cv = threading.Condition()  # guards docs, due and shown
        self.docs = {}   # uri -> text of each open document
        self.due = {}    # uri -> monotonic time its pending check may start
        self.shown = {}  # uri -> uris its last check published diagnostics on
        self.shutdown_requested = False
        threading.Thread(target=self.worker, daemon=True).start()

    # --- JSON-RPC output ---------------------------------------------------------------------
    def send(self, msg):
        body = json.dumps(msg, ensure_ascii=False).encode("utf-8")
        with self.out_lock:
            self.out.write(b"Content-Length: %d\r\n\r\n" % len(body) + body)
            self.out.flush()

    def reply(self, msg_id, result):
        self.send({"jsonrpc": "2.0", "id": msg_id, "result": result})

    def notify(self, method, params):
        self.send({"jsonrpc": "2.0", "method": method, "params": params})

    def log(self, text):
        self.notify("window/logMessage", {"type": 3, "message": text})

    # --- requests and notifications ----------------------------------------------------------
    def handle(self, msg):
        method = msg.get("method")
        params = msg.get("params") or {}
        if method is None:
            return  # a response; this server sends no requests
        if method == "initialize":
            self.reply(msg["id"], {
                "capabilities": {
                    "textDocumentSync": {"openClose": True, "change": 1, "save": {"includeText": False}},
                },
                "serverInfo": {"name": "occ-lsp"},
            })
        elif method == "shutdown":
            self.shutdown_requested = True
            self.reply(msg["id"], None)
        elif method == "exit":
            sys.exit(0 if self.shutdown_requested else 1)
        elif method == "textDocument/didOpen":
            doc = params["textDocument"]
            self.update(doc["uri"], doc["text"], 0)
        elif method == "textDocument/didChange":
            changes = params["contentChanges"]
            if changes:  # full sync: the last change holds the whole text
                self.update(params["textDocument"]["uri"], changes[-1]["text"], DEBOUNCE)
        elif method == "textDocument/didSave":
            self.update(params["textDocument"]["uri"], None, 0)
        elif method == "textDocument/didClose":
            uri = params["textDocument"]["uri"]
            with self.cv:
                self.docs.pop(uri, None)
                self.due.pop(uri, None)
                gone = self.shown.pop(uri, set())
            for u in gone:
                self.notify("textDocument/publishDiagnostics", {"uri": u, "diagnostics": []})
        elif "id" in msg:
            self.send({"jsonrpc": "2.0", "id": msg["id"],
                       "error": {"code": -32601, "message": "method not supported: %s" % method}})

    def update(self, uri, text, delay):
        with self.cv:
            if text is not None:
                self.docs[uri] = text
            if uri in self.docs:
                self.due[uri] = time.monotonic() + delay
                self.cv.notify()

    # --- checking ----------------------------------------------------------------------------
    def worker(self):
        while True:
            with self.cv:
                while True:
                    if self.due:
                        uri, when = min(self.due.items(), key=lambda kv: kv[1])
                        wait = when - time.monotonic()
                        if wait <= 0:
                            del self.due[uri]
                            text = self.docs.get(uri)
                            break
                        self.cv.wait(wait)
                    else:
                        self.cv.wait()
            if text is not None:
                self.check(uri, text)

    def run_occ(self, path, text):
        # Run in the document's directory and name it relatively: occ refuses paths with spaces or
        # shell characters, which a user's directory may well have.
        cwd, name = os.path.split(path)
        try:
            r = subprocess.run([self.occ, "check", "-", "--assume-path", name, "--diagnostics=json"],
                               input=text.encode("utf-8"), cwd=cwd or None,
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=CHECK_TIMEOUT)
            out = r.stdout.decode("utf-8", "replace")
            return cwd, json.loads(out)
        except (OSError, subprocess.TimeoutExpired, ValueError) as e:
            return cwd, [{"file": name, "line": 0, "column": 0, "severity": "error", "kind": "error",
                          "code": "", "message": "occ check could not run (%s): %s" % (self.occ, e)}]

    def check(self, uri, text):
        path = uri_to_path(uri)
        started = time.monotonic()
        cwd, diags = self.run_occ(path, text)
        self.log("occ check %s: %d diagnostic(s) in %.2f s" % (os.path.basename(path), len(diags),
                                                               time.monotonic() - started))
        by_uri = {}
        for d in diags:
            file_path = os.path.normpath(os.path.join(cwd, d.get("file") or path))
            if d.get("line", 0) <= 0 or same_file(file_path, path):
                target, source = uri, text
            else:
                target = Path(file_path).as_uri()
                with self.cv:
                    source = self.docs.get(target)
                if source is None:
                    try:
                        source = Path(file_path).read_text(encoding="utf-8", errors="replace")
                    except OSError:
                        source = ""
            line = max(d.get("line", 0) - 1, 0)
            lines = source.split("\n")
            line_text = lines[line].rstrip("\r") if line < len(lines) else ""
            by_uri.setdefault(target, []).append({
                "range": to_range(line_text, line, d.get("column", 0)),
                "severity": 2 if d.get("severity") == "warning" else 1,
                "code": d.get("code", ""),
                "source": "occ",
                "message": d.get("message", ""),
            })
        with self.cv:
            if self.docs.get(uri) is not text or uri in self.due:
                return  # edited or closed while occ ran: a newer check publishes instead
            stale = self.shown.get(uri, set()) - set(by_uri)
            self.shown[uri] = set(by_uri)
        for u in stale:
            self.notify("textDocument/publishDiagnostics", {"uri": u, "diagnostics": []})
        if uri not in by_uri:
            by_uri[uri] = []
        for u, ds in by_uri.items():
            self.notify("textDocument/publishDiagnostics", {"uri": u, "diagnostics": ds})


def main():
    server = Server(find_occ(sys.argv), sys.stdout.buffer)
    stdin = sys.stdin.buffer
    while True:
        msg = read_message(stdin)
        if msg is None:
            sys.exit(0 if server.shutdown_requested else 1)
        if msg:
            try:
                server.handle(msg)
            except (KeyError, TypeError) as e:
                if "id" in msg:
                    server.send({"jsonrpc": "2.0", "id": msg["id"],
                                 "error": {"code": -32602, "message": "invalid params: %s" % e}})


if __name__ == "__main__":
    main()
