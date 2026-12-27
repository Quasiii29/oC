#!/usr/bin/env python3
"""oC language server: the Language Server Protocol over stdio, backed by `occ check`.

Each open .oc document is checked when it is opened, saved, and after a short pause in typing.
Its current text goes to `occ check - --assume-path <name> --diagnostics=json` on stdin, run in
the document's directory, so unsaved edits are checked and imports resolve as they do for
`occ build`. The compiler reports all errors about names in one run, and else stops at its first
error, possibly in a file the document imports.

Navigation (outline, go to definition, find references, hover) uses `occ check --symbols`: every
declaration of the document's program and every use of each name, resolved by the compiler. It
needs only a parse; while the text does not parse, the last index is kept.

Completion offers the names in scope at the cursor and the keywords, the fields of a struct after
`x.` or `x.y.`, the variants of an enum after `Enum.`, what a named import offers after `http.`, and
std/ and nearby modules in an import. Signature help shows the parameters of the function whose call
the cursor is in.

Rename changes names that no other file can use (locals, private declarations, names of imports) and
only if the program with the new name means the same: the compiler reads both.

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
IMPORT_PREFIX_RE = re.compile(r'^\s*import\s+"([^"]*)$')
MEMBER_RE = re.compile(r"([A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*)\.\w*$")
CALLEE_RE = re.compile(r"([A-Za-z_]\w*(?:\.[A-Za-z_]\w*)?)\s*(?:<[^<>()]*>)?\s*$")
NUMBERED_RE = re.compile(r"(?:[*&\s]|mut\s|\[[^\]]*\])*#(\d+)")
WORD_RE = re.compile(r"[A-Za-z_]\w*")
NAME_RE = re.compile(r"(?!__|_\Z)[A-Za-z_]\w*\Z", re.ASCII)
KEYWORDS = ["as", "break", "catch", "continue", "defer", "else", "enum", "extern", "false", "fn", "for",
            "if", "import", "in", "let", "match", "mut", "packed", "print", "pub", "return", "struct", "true",
            "try", "unsafe", "while"]
PRINT_DOC = ("**`%s`** — prints one or more values next to each other%s: integers, `bool`, floats, "
             "strings and `[N]u8` as text. No spaces are added.\n\n```oc\n%s\n```")
KEYWORD_DOCS = {
    "print": PRINT_DOC % ("print", " and ends the line", 'print("x = ", x, ", y = ", y);'),
    "write": PRINT_DOC % ("write", ", without ending the line", 'write("Your name: ");'),
    "unsafe": (
        "**`unsafe`** — lexically scoped block (`unsafe { ... }`) permitting raw pointer indexing, "
        "pointer arithmetic, integer-to-pointer casts (other than literal `(0).as(*T)`), reinterpreting "
        "or const-to-mut pointer casts, and calls to `extern fn` or `unsafe fn`. "
        "Does not disable overflow, null, slice bounds, lifetime, descriptor, or taint checks.\n\n"
        "On a function (`unsafe fn`), marks a safety contract callers must uphold; its body is not "
        "implicitly unsafe."
    ),
}
# LSP CompletionItemKind of each kind of oC symbol
COMPLETION_KIND = {"function": 3, "struct": 22, "field": 5, "enum": 13, "variant": 20, "constant": 21,
                   "parameter": 6, "variable": 6, "type_parameter": 25, "module": 9}

# LSP SymbolKind of each kind of oC symbol
SYMBOL_KIND = {"function": 12, "struct": 23, "field": 8, "enum": 10, "variant": 22, "constant": 14,
               "parameter": 13, "variable": 13, "type_parameter": 26, "module": 2}


def find_occ(argv):
    occ = argv[argv.index("--occ") + 1] if "--occ" in argv else os.environ.get("OCC")
    if occ:
        # occ runs in each document's directory: a relative path must not depend on it
        return os.path.abspath(occ) if os.path.dirname(occ) else occ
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


def str_index(line_text, character):
    """Index into line_text of the 0-based UTF-16 column character."""
    units = 0
    for i, ch in enumerate(line_text):
        if units >= character:
            return i
        units += 2 if ord(ch) > 0xFFFF else 1
    return len(line_text)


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


class Refused(Exception):
    """A request that cannot be done, with the reason to show."""


PARSE_ERROR = object()  # a framed message whose body is not JSON in UTF-8
EOF = object()          # the end of input: unlike None, never a message (a body can be `null`)
MAX_BODY = 64 << 20     # bytes; a document is at most 2 MiB of source, a few times that as JSON


def read_message(stream):
    """The next message: a dict (or other JSON value, None for `null`), {} for a frame without
    a length, PARSE_ERROR for one that cannot be decoded or has a length that is negative or
    over MAX_BODY (its body is not read: the frame after it may still be read), EOF at the end
    of input."""
    length = None
    while True:
        header = stream.readline()
        if not header:
            return EOF
        header = header.strip()
        if not header:
            break
        name, _, value = header.decode("ascii", "replace").partition(":")
        if name.strip().lower() == "content-length":
            try:
                length = int(value.strip())
            except ValueError:
                return PARSE_ERROR
    if length is None:
        return {}
    if length < 0 or length > MAX_BODY:
        return PARSE_ERROR
    try:
        return json.loads(stream.read(length).decode("utf-8"))
    except (ValueError, MemoryError):  # not JSON or not UTF-8 (both ValueError), or no memory
        return PARSE_ERROR


def split_args(text):
    """The type arguments in "Item, Pair<A, B>"."""
    args, depth, start = [], 0, 0
    for i, ch in enumerate(text + ","):
        if ch == "," and depth == 0:
            args.append(text[start:i].strip())
            start = i + 1
        depth += {"<": 1, "[": 1, ">": -1, "]": -1}.get(ch, 0)
    return args


class Index:
    """The output of `occ check --symbols` for one document's program."""

    def __init__(self, data, cwd):
        self.files = [os.path.normpath(os.path.join(cwd, f)) for f in data["files"]]
        self.root = data["root"]                # the document
        self.sees = set(data["sees"])           # files whose public names it uses without a prefix
        self.syms = data["symbols"]
        self.raw = data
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
        """The symbol whose use or declaration covers byte column col of line or ends right before
        it (a cursor behind a name), or None."""
        for l, c, s in self.refs.get(norm(path), ()):
            if l == line and c <= col <= c + len(self.syms[s]["name"].encode("utf-8")):
                return s
        key = norm(path)
        for s, sym in enumerate(self.syms):
            f, l, c = sym["at"]
            if l == line and c <= col <= c + len(sym["name"].encode("utf-8")) and norm(self.files[f]) == key:
                return s
        return None

    def children(self, s, kind):
        return [i for i in self.kids.get(s, ()) if self.syms[i]["kind"] == kind]

    def visible(self, line, col):
        """name -> symbol for what a name at byte column col of a line of the document means: the
        innermost local in scope there, else its own or a public name of a file it imports."""
        here, out = (line, col), {}
        for s, sym in enumerate(self.syms):  # globals first, then locals in declaration order
            end, file = sym.get("scope_end"), sym["at"][0]
            if end is None:
                if sym["parent"] == -1 and (file == self.root or (file in self.sees and sym.get("pub"))):
                    out[sym["name"]] = s
            elif file == self.root and (sym["at"][1], sym["at"][2]) < here < (end[1], end[2]):
                out[sym["name"]] = s
        return out

    def field(self, typ, st, name):
        """(type, struct) of the field called name of struct st, or ("", None). typ is the numbered
        type with that struct and has its type arguments: with #1<#2> the T of a field is #2."""
        f = next((f for f in self.children(st, "field") if self.syms[f]["name"] == name), None) if st is not None else None
        if f is None:
            return "", None
        written = self.syms[f].get("numbered")
        if written is None:
            return "", self.syms[f].get("of")
        params = [self.syms[p]["name"] for p in self.children(st, "type_parameter")]
        given = dict(zip(params, split_args(typ[typ.find("<") + 1:typ.rfind(">")]) if "<" in typ else []))
        written = WORD_RE.sub(lambda m: given.get(m[0], m[0]), written)
        m = NUMBERED_RE.match(written)
        return written, int(m[1]) if m and self.syms[int(m[1])]["kind"] == "struct" else None

    def offered(self, module):
        """What stands after `http.`: the public names of the files behind a named import."""
        files = set(self.syms[module].get("offers", ()))
        return [s for s in self.kids.get(-1, ()) if self.syms[s].get("pub") and self.syms[s]["at"][0] in files]

    def function(self, name):
        """The function that the document calls name: parse or http.parse."""
        module, _, member = name.rpartition(".")
        names = self.kids.get(-1, ())
        if module:
            names = [f for s in names if self.syms[s]["kind"] == "module" and self.syms[s]["name"] == module
                     for f in self.offered(s)]
        else:
            names = sorted((s for s in names if self.syms[s]["at"][0] == self.root
                            or (self.syms[s]["at"][0] in self.sees and self.syms[s].get("pub"))),
                           key=lambda s: self.syms[s]["at"][0] != self.root)
        return next((s for s in names if self.syms[s]["kind"] == "function" and self.syms[s]["name"] == member), None)

    def signature(self, s):
        sym = self.syms[s]
        name, kind, typ = sym["name"], sym["kind"], sym["type"]
        if kind == "function":
            tps = [self.syms[i]["name"] for i in self.children(s, "type_parameter")]
            ps = ["%s: %s" % (self.syms[i]["name"], self.syms[i]["type"]) for i in self.children(s, "parameter")]
            prefix = "unsafe fn" if sym.get("unsafe") else "fn"
            text = "%s %s%s(%s)" % (prefix, name, "<%s>" % ", ".join(tps) if tps else "", ", ".join(ps))
            return text + (" -> " + typ if typ else "")
        if kind == "struct":
            fields = ["    %s: %s," % (self.syms[i]["name"], self.syms[i]["type"]) for i in self.children(s, "field")]
            return "struct %s {\n%s\n}" % (name, "\n".join(fields)) if fields else "struct %s {}" % name
        if kind == "enum":
            return "enum %s { %s }" % (name, ", ".join(self.syms[i]["name"] for i in self.children(s, "variant")))
        if kind == "module":
            return 'import "%s" as %s' % (typ, name)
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
                    "completionProvider": {"triggerCharacters": [".", "\"", "/"]},
                    "signatureHelpProvider": {"triggerCharacters": ["(", ","]},
                    "renameProvider": {"prepareProvider": True},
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
        elif method == "textDocument/completion":
            self.reply(msg["id"], self.completion(params))
        elif method == "textDocument/signatureHelp":
            self.reply(msg["id"], self.signature_help(params))
        elif method == "textDocument/prepareRename":
            self.reply(msg["id"], self.prepare_rename(params))
        elif method == "textDocument/rename":
            self.reply(msg["id"], self.rename(params))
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
        index, s, uri = self.lookup(params)
        if s is not None:
            return {"contents": {"kind": "markdown", "value": "```oc\n%s\n```" % index.signature(s)}}
        with self.cv:
            text = self.docs.get(uri, "")
        pos = params["position"]
        line_text = self.line(text, pos["line"])
        idx = str_index(line_text, pos["character"])
        if idx < len(line_text) and (line_text[idx].isalnum() or line_text[idx] == "_"):
            a = idx
            while a > 0 and (line_text[a - 1].isalnum() or line_text[a - 1] == "_"):
                a -= 1
            b = idx + 1
            while b < len(line_text) and (line_text[b].isalnum() or line_text[b] == "_"):
                b += 1
            doc = KEYWORD_DOCS.get(line_text[a:b])
            if doc:
                return {"contents": {"kind": "markdown", "value": doc}}
        return None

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

    # --- completion --------------------------------------------------------------------------
    def std_root(self):
        if os.environ.get("OC_HOME"):
            return os.path.join(os.environ["OC_HOME"], "std")
        exe = shutil.which(self.occ) or self.occ  # occ finds std/ next to its real bin/ directory
        return str(Path(exe).resolve().parent.parent / "std")

    def import_items(self, uri, typed):
        names = set()
        std = self.std_root()
        for dirpath, _, files in os.walk(std):
            for f in files:
                if f.endswith(".oc"):
                    names.add("std/" + os.path.relpath(os.path.join(dirpath, f), std).replace(os.sep, "/"))
        here = os.path.dirname(uri_to_path(uri))
        try:
            for f in os.listdir(here):
                if f.endswith(".oc") and norm(os.path.join(here, f)) != norm(uri_to_path(uri)):
                    names.add(f)
        except OSError:
            pass
        return [{"label": n, "kind": 17} for n in sorted(names) if n.startswith(typed)]

    def item(self, index, s):
        sym = index.syms[s]
        return {"label": sym["name"], "kind": COMPLETION_KIND.get(sym["kind"], 6), "detail": index.signature(s)}

    def completion(self, params):
        uri, pos = params["textDocument"]["uri"], params["position"]
        with self.cv:
            index, text = self.index.get(uri), self.docs.get(uri, "")
        line_text = self.line(text, pos["line"])
        prefix = line_text[:str_index(line_text, pos["character"])]
        m = IMPORT_PREFIX_RE.match(prefix)
        if m:
            return self.import_items(uri, m.group(1))
        keywords = [{"label": k, "kind": 14} for k in KEYWORDS + ["write"]] # built in, but no keyword
        if index is None:
            return keywords
        visible = index.visible(pos["line"] + 1, len(prefix.encode("utf-8")) + 1)
        m = MEMBER_RE.search(prefix)
        if m is None:
            return keywords + [self.item(index, s) for s in visible.values()]
        chain = m.group(1).split(".")
        s = visible.get(chain[0])
        if s is not None and index.syms[s]["kind"] == "module": # http. or http.Method.
            offered = index.offered(s)
            if len(chain) == 1:
                return [self.item(index, o) for o in offered]
            chain = chain[1:]
            s = next((o for o in offered if index.syms[o]["name"] == chain[0]
                      and index.syms[o]["kind"] in ("enum", "constant")), None)
        if s is None:
            return []
        if index.syms[s]["kind"] == "enum":
            return [self.item(index, v) for v in index.children(s, "variant")] if len(chain) == 1 else []
        typ, st = index.syms[s].get("numbered", ""), index.syms[s].get("of")
        for name in chain[1:]:
            typ, st = index.field(typ, st, name)
        return [self.item(index, f) for f in index.children(st, "field")] if st is not None else []

    def signature_help(self, params):
        uri, pos = params["textDocument"]["uri"], params["position"]
        with self.cv:
            index, text = self.index.get(uri), self.docs.get(uri, "")
        if index is None:
            return None
        lines = text.split("\n")
        line_text = self.line(text, pos["line"])
        before = "\n".join(lines[max(0, pos["line"] - 20):pos["line"]] + [line_text[:str_index(line_text, pos["character"])]])
        # shortcut: parentheses and commas inside string literals are counted too; tokenize the
        # text if calls with such strings need correct help.
        parens = braces = commas = 0
        for i in range(len(before) - 1, -1, -1):
            ch = before[i]
            if ch == ")":
                parens += 1
            elif ch == "(":
                if parens > 0:
                    parens -= 1
                    continue
                m = CALLEE_RE.search(before[:i])
                s = index.function(m.group(1)) if m else None
                if s is None:
                    return None
                ps = index.children(s, "parameter")
                return {"signatures": [{"label": index.signature(s), "parameters": [
                    {"label": "%s: %s" % (index.syms[p]["name"], index.syms[p]["type"])} for p in ps]}],
                    "activeSignature": 0, "activeParameter": min(commas, max(len(ps) - 1, 0))}
            elif ch == "}":
                braces += 1
            elif ch == "{":
                if braces == 0:
                    return None  # the start of a block: not inside a call
                braces -= 1
            elif ch == ";" and parens == 0 and braces == 0:
                return None
            elif ch == "," and parens == 0 and braces == 0:
                commas += 1
        return None

    # --- rename ------------------------------------------------------------------------------
    def ask_occ(self, path, text, mode):
        try:
            return self.run_occ(path, text, mode)
        except (OSError, subprocess.TimeoutExpired) as e:
            raise Refused("occ check could not run (%s): %s" % (self.occ, e))

    def rename_target(self, params):
        """(index of the document as it is now, its text, the symbol at the position)."""
        uri, pos = params["textDocument"]["uri"], params["position"]
        with self.cv:
            text = self.docs.get(uri)
        if text is None:
            raise Refused("this file is not open")
        path = uri_to_path(uri)
        cwd, status, out = self.ask_occ(path, text, "--symbols")
        if status != 0:
            raise Refused("the file has a syntax error; fix that first")
        index = Index(json.loads(out), cwd)
        s = index.at(path, pos["line"] + 1, byte_col(self.line(text, pos["line"]), pos["character"]))
        if s is None or index.syms[s]["name"] == "_":
            raise Refused("no name that can be changed stands here")
        sym = index.syms[s]
        name, owner = sym["name"], index.syms[sym["parent"]] if sym["kind"] in ("field", "variant") else sym
        if sym["at"][0] != index.root:
            raise Refused("'%s' is declared in %s; rename it there" % (name, os.path.basename(index.files[sym["at"][0]])))
        if owner.get("pub"):
            raise Refused("'%s' is public: other files may use it, and they would not be changed" % owner["name"])
        if sym["kind"] == "function" and (name == "main" or sym.get("extern")):
            raise Refused("the program starts at main" if name == "main" else "'%s' is defined outside of this program" % name)
        return index, text, s

    def prepare_rename(self, params):
        index, text, s = self.rename_target(params)
        pos = params["position"]
        col = byte_col(self.line(text, pos["line"]), pos["character"])
        name = index.syms[s]["name"]
        places = [(l, c) for p, l, c in index.uses[s] + [index.decl(s)] if norm(p) == norm(index.files[index.root])]
        line, start = next((l, c) for l, c in places
                           if l == pos["line"] + 1 and c <= col <= c + len(name.encode("utf-8")))
        return {"range": to_range(self.line(text, line - 1), line - 1, start), "placeholder": name}

    def rename(self, params):
        uri, new = params["textDocument"]["uri"], params["newName"]
        index, text, s = self.rename_target(params)
        if not NAME_RE.match(new) or new in KEYWORDS:
            raise Refused("'%s' cannot be a name" % new)
        root, places = norm(index.files[index.root]), index.uses[s] + [index.decl(s)]
        if any(norm(p) != root for p, _, _ in places):
            raise Refused("'%s' is used in other files" % index.syms[s]["name"])
        old, lines, edits = index.syms[s]["name"], text.split("\n"), []
        for line, col in sorted({(l, c) for _, l, c in places}, reverse=True):
            edits.append({"range": to_range(self.line(text, line - 1), line - 1, col), "newText": new})
            raw = lines[line - 1].encode("utf-8")
            lines[line - 1] = (raw[:col - 1] + new.encode("utf-8") + raw[col - 1 + len(old.encode("utf-8")):]).decode("utf-8")
        # The compiler reads the program with the new name: every name must mean what it did.
        path, changed = uri_to_path(uri), "\n".join(lines)
        _, status, out = self.ask_occ(path, changed, "--symbols")
        shape = lambda data: ([r[0] for r in data["refs"]], [(x["kind"], x["parent"]) for x in data["symbols"]])
        if status != 0 or shape(json.loads(out)) != shape(index.raw):
            raise Refused("'%s' has another meaning somewhere in this file" % new)
        for t, why in ((text, "the program has an error, which could hide a use of the name; fix that first"),
                       (changed, "the program would not compile with the name '%s'" % new)):
            if any(d.get("severity") != "warning" for d in json.loads(self.ask_occ(path, t, "--diagnostics=json")[2])):
                raise Refused(why)
        with self.cv:
            if self.docs.get(uri) is not text:
                raise Refused("the file changed in the meantime; try again")
        return {"changes": {uri: edits}}


def answer(server, msg):
    try:
        server.handle(msg)
    except Refused as e:
        server.send({"jsonrpc": "2.0", "id": msg["id"], "error": {"code": -32803, "message": str(e)}})
    except (KeyError, TypeError, AttributeError, ValueError, IndexError) as e:
        if "id" in msg:
            server.send({"jsonrpc": "2.0", "id": msg["id"],
                         "error": {"code": -32602, "message": "invalid params: %s" % e}})


def main():
    server = Server(find_occ(sys.argv), sys.stdout.buffer)
    stdin = sys.stdin.buffer
    while True:
        msg = read_message(stdin)
        if msg is EOF:
            sys.exit(0 if server.shutdown_requested else 1)
        if msg is PARSE_ERROR:  # answer and go on with the next message, as LSP expects
            server.send({"jsonrpc": "2.0", "id": None, "error": {"code": -32700, "message": "parse error"}})
        elif not isinstance(msg, dict):
            server.send({"jsonrpc": "2.0", "id": None, "error": {"code": -32600, "message": "invalid request"}})
        elif msg:
            if msg.get("method") in ("textDocument/prepareRename", "textDocument/rename"):
                # these run the compiler: other requests need not wait for it
                threading.Thread(target=answer, args=(server, msg), daemon=True).start()
            else:
                answer(server, msg)


if __name__ == "__main__":
    main()
