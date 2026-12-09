#!/usr/bin/env python3
"""oC language server: the Language Server Protocol over stdio, backed by `occ check`.

Each open .oc document is checked when it is opened, saved, and after a short pause in typing.
Its current text goes to `occ check - --assume-path <name> --diagnostics=json` on stdin, run in
the document's directory, so unsaved edits are checked and imports resolve as they do for
`occ build`. The compiler stops at its first error, so a check shows at most one diagnostic,
possibly in a file the document imports.

Navigation (outline, go to definition, find references, hover) uses `occ check --symbols`: every
declaration of the document's program and every use of each name, resolved by the compiler. It
needs only a parse; while the text does not parse, the last index is kept.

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
IMPORT_RE = re.compile(r'^\s*import\s+"([^"]*)"')

# LSP SymbolKind of each kind of oC symbol
SYMBOL_KIND = {"function": 12, "struct": 23, "field": 8, "enum": 10, "variant": 22, "constant": 14,
               "parameter": 13, "variable": 13, "type_parameter": 26}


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


def norm(path):
    return os.path.normcase(os.path.abspath(path))


def utf16_len(s):
    return len(s.encode("utf-16-le")) // 2


def utf16_col(line_text, byte_col):
    """0-based UTF-16 column of the 1-based byte column byte_col."""
    return utf16_len(line_text.encode("utf-8")[:max(byte_col - 1, 0)].decode("utf-8", "replace"))


def byte_col(line_text, character):
    """1-based byte column of the 0-based UTF-16 column character."""
    units = 0
    for i, ch in enumerate(line_text):
        if units >= character:
            return len(line_text[:i].encode("utf-8")) + 1
        units += 2 if ord(ch) > 0xFFFF else 1
    return len(line_text.encode("utf-8")) + 1


def to_range(line_text, line, col):
    """LSP range of the token that starts at 1-based byte column col."""
    raw = line_text.encode("utf-8")
    start = max(col - 1, 0)
    end = start
    while end < len(raw) and (raw[end:end + 1].isalnum() or raw[end:end + 1] == b"_"):
        end += 1
    if end == start:
        end = min(start + 1, len(raw))
    a = utf16_col(line_text, start + 1)
    b = utf16_col(line_text, end + 1)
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


class Index:
    """The output of `occ check --symbols` for one document's program."""

    def __init__(self, data, cwd):
        self.files = [os.path.normpath(os.path.join(cwd, f)) for f in data["files"]]
        self.syms = data["symbols"]
        self.refs = {}                          # norm(path) -> [(line, column, symbol)]
        self.uses = [[] for _ in self.syms]     # symbol -> [(path, line, column)]
        self.kids = {}                          # symbol -> its fields, variants, parameters...
        for s, sym in enumerate(self.syms):
            self.kids.setdefault(sym["parent"], []).append(s)
        for s, f, line, col in data["refs"]:
            path = self.files[f]
            self.refs.setdefault(norm(path), []).append((line, col, s))
            self.uses[s].append((path, line, col))

    def decl(self, s):
        f, line, col = self.syms[s]["at"]
        return self.files[f], line, col

    def at(self, path, line, col):
        """The symbol whose use or declaration covers byte column col of line, or None."""
        for l, c, s in self.refs.get(norm(path), ()):
            if l == line and c <= col < c + len(self.syms[s]["name"].encode("utf-8")):
                return s
        key = norm(path)
        for s, sym in enumerate(self.syms):
            f, l, c = sym["at"]
            if l == line and c <= col < c + len(sym["name"].encode("utf-8")) and norm(self.files[f]) == key:
                return s
        return None

    def children(self, s, kind):
        return [i for i in self.kids.get(s, ()) if self.syms[i]["kind"] == kind]

    def signature(self, s):
        sym = self.syms[s]
        name, kind, typ = sym["name"], sym["kind"], sym["type"]
        if kind == "function":
            tps = [self.syms[i]["name"] for i in self.children(s, "type_parameter")]
            ps = ["%s: %s" % (self.syms[i]["name"], self.syms[i]["type"]) for i in self.children(s, "parameter")]
            text = "fn %s%s(%s)" % (name, "<%s>" % ", ".join(tps) if tps else "", ", ".join(ps))
            return text + (" -> " + typ if typ else "")
        if kind == "struct":
            fields = ["    %s: %s," % (self.syms[i]["name"], self.syms[i]["type"]) for i in self.children(s, "field")]
            return "struct %s {\n%s\n}" % (name, "\n".join(fields)) if fields else "struct %s {}" % name
        if kind == "enum":
            return "enum %s { %s }" % (name, ", ".join(self.syms[i]["name"] for i in self.children(s, "variant")))
        if kind == "field":
            return "%s.%s: %s" % (self.syms[sym["parent"]]["name"], name, typ)
        if kind == "variant":
            return "%s.%s" % (self.syms[sym["parent"]]["name"], name)
        if kind == "constant":
            return "let %s: %s" % (name, typ) if typ else "let %s" % name
        if kind == "parameter":
            return "%s: %s (parameter of %s)" % (name, typ, self.syms[sym["parent"]]["name"])
        if kind == "type_parameter":
            return "%s (type parameter of %s)" % (name, self.syms[sym["parent"]]["name"])
        return "let %s: %s" % (name, typ) if typ else "let %s" % name


class Server:
    def __init__(self, occ, out):
        self.occ = occ
        self.out = out
        self.out_lock = threading.Lock()
        self.cv = threading.Condition()  # guards docs, due, shown and index
        self.docs = {}   # uri -> text of each open document
        self.due = {}    # uri -> monotonic time its pending check may start
        self.shown = {}  # uri -> uris its last check published diagnostics on
        self.index = {}  # uri -> Index of its program, from the last text that parsed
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
                    "documentSymbolProvider": True,
                    "definitionProvider": True,
                    "referencesProvider": True,
                    "hoverProvider": True,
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
                self.index.pop(uri, None)
                gone = self.shown.pop(uri, set())
            for u in gone:
                self.notify("textDocument/publishDiagnostics", {"uri": u, "diagnostics": []})
        elif method == "textDocument/documentSymbol":
            self.reply(msg["id"], self.document_symbols(params["textDocument"]["uri"]))
        elif method == "textDocument/definition":
            self.reply(msg["id"], self.definition(params))
        elif method == "textDocument/references":
            self.reply(msg["id"], self.references(params))
        elif method == "textDocument/hover":
            self.reply(msg["id"], self.hover(params))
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

    def run_occ(self, path, text, mode):
        # Run in the document's directory and name it relatively: occ refuses paths with spaces or
        # shell characters, which a user's directory may well have.
        cwd, name = os.path.split(path)
        r = subprocess.run([self.occ, "check", "-", "--assume-path", name, mode],
                           input=text.encode("utf-8"), cwd=cwd or None,
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=CHECK_TIMEOUT)
        return cwd, r.returncode, r.stdout.decode("utf-8", "replace")

    def check(self, uri, text):
        path = uri_to_path(uri)
        started = time.monotonic()
        try:
            cwd, _, out = self.run_occ(path, text, "--diagnostics=json")
            diags = json.loads(out)
        except (OSError, subprocess.TimeoutExpired, ValueError) as e:
            cwd = os.path.dirname(path)
            diags = [{"file": os.path.basename(path), "line": 0, "column": 0, "severity": "error",
                      "code": "", "message": "occ check could not run (%s): %s" % (self.occ, e)}]
        index = None
        try:
            _, rc, out = self.run_occ(path, text, "--symbols")
            if rc == 0:
                index = Index(json.loads(out), cwd)
        except (OSError, subprocess.TimeoutExpired, ValueError, KeyError, IndexError, TypeError):
            pass  # keep the last index
        self.log("occ check %s: %d diagnostic(s), index %s, %.2f s" % (
            os.path.basename(path), len(diags), "updated" if index else "kept", time.monotonic() - started))
        by_uri = {}
        for d in diags:
            file_path = os.path.normpath(os.path.join(cwd, d.get("file") or path))
            if d.get("line", 0) <= 0 or norm(file_path) == norm(path):
                target, source = uri, text
            else:
                target = Path(file_path).as_uri()
                source = self.text_of(file_path)
            line = max(d.get("line", 0) - 1, 0)
            by_uri.setdefault(target, []).append({
                "range": to_range(self.line(source, line), line, d.get("column", 0)),
                "severity": 2 if d.get("severity") == "warning" else 1,
                "code": d.get("code", ""),
                "source": "occ",
                "message": d.get("message", ""),
            })
        with self.cv:
            if self.docs.get(uri) is not text or uri in self.due:
                return  # edited or closed while occ ran: a newer check publishes instead
            if index is not None:
                self.index[uri] = index
            stale = self.shown.get(uri, set()) - set(by_uri)
            self.shown[uri] = set(by_uri)
        for u in stale:
            self.notify("textDocument/publishDiagnostics", {"uri": u, "diagnostics": []})
        if uri not in by_uri:
            by_uri[uri] = []
        for u, ds in by_uri.items():
            self.notify("textDocument/publishDiagnostics", {"uri": u, "diagnostics": ds})

    # --- navigation --------------------------------------------------------------------------
    def text_of(self, path):
        """The text of a file: its open document's if it is open, else what is on disk."""
        with self.cv:
            for uri, text in self.docs.items():
                if norm(uri_to_path(uri)) == norm(path):
                    return text
        try:
            return Path(path).read_text(encoding="utf-8", errors="replace")
        except OSError:
            return ""

    @staticmethod
    def line(text, n):
        lines = text.split("\n")
        return lines[n].rstrip("\r") if 0 <= n < len(lines) else ""

    def uri_for(self, path, doc_uri):
        return doc_uri if norm(path) == norm(uri_to_path(doc_uri)) else Path(path).as_uri()

    def location(self, path, line, col, doc_uri, texts):
        if path not in texts:
            texts[path] = self.text_of(path)
        return {"uri": self.uri_for(path, doc_uri),
                "range": to_range(self.line(texts[path], line - 1), line - 1, col)}

    def lookup(self, params):
        """(index, symbol, document uri) at the request's position; symbol None if nothing is there."""
        uri = params["textDocument"]["uri"]
        with self.cv:
            index, text = self.index.get(uri), self.docs.get(uri, "")
        if index is None:
            return None, None, uri
        pos = params["position"]
        line_text = self.line(text, pos["line"])
        return index, index.at(uri_to_path(uri), pos["line"] + 1, byte_col(line_text, pos["character"])), uri

    def definition(self, params):
        index, s, uri = self.lookup(params)
        if index is not None and s is not None:
            path, line, col = index.decl(s)
            return self.location(path, line, col, uri, {})
        # import "x.oc": the file it names
        with self.cv:
            text = self.docs.get(uri, "")
        m = IMPORT_RE.match(self.line(text, params["position"]["line"]))
        if index is None or m is None:
            return None
        name = m.group(1) if m.group(1).endswith(".oc") else m.group(1) + ".oc"
        here = norm(os.path.join(os.path.dirname(uri_to_path(uri)), name))
        tail = os.path.normcase(os.path.normpath(name))
        for f in sorted(index.files, key=lambda f: norm(f) != here):
            if norm(f) == here or norm(f).endswith(os.sep + tail):
                return {"uri": Path(f).as_uri(), "range": {"start": {"line": 0, "character": 0},
                                                         "end": {"line": 0, "character": 0}}}
        return None

    def references(self, params):
        index, s, uri = self.lookup(params)
        if s is None:
            return []
        texts = {}
        places = list(index.uses[s])
        if params.get("context", {}).get("includeDeclaration", True):
            places.insert(0, index.decl(s))
        return [self.location(p, l, c, uri, texts) for p, l, c in places]

    def hover(self, params):
        index, s, _ = self.lookup(params)
        if s is None:
            return None
        return {"contents": {"kind": "markdown", "value": "```oc\n%s\n```" % index.signature(s)}}

    def document_symbols(self, uri):
        with self.cv:
            index = self.index.get(uri)
        if index is None:
            return []
        path = uri_to_path(uri)
        texts = {}
        result = []

        def item(s):
            f, line, col = index.syms[s]["at"]
            rng = self.location(index.files[f], line, col, uri, texts)["range"]
            sym = index.syms[s]
            return {"name": sym["name"], "kind": SYMBOL_KIND.get(sym["kind"], 13), "detail": sym["type"],
                    "range": rng, "selectionRange": rng, "children": []}

        for s, sym in enumerate(index.syms):
            f = sym["at"][0]
            if sym["parent"] != -1 or norm(index.files[f]) != norm(path):
                continue
            it = item(s)
            for kind in ("field", "variant"):
                it["children"] += [item(c) for c in index.children(s, kind)]
            result.append(it)
        return result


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
