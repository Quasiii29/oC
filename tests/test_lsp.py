#!/usr/bin/env python3
"""Scripted LSP client: starts tools/lsp/occ_lsp.py, opens and edits documents, and checks the
diagnostics, navigation and completion it answers with. Usage: test_lsp.py [path/to/occ] [--occ-lsp]
With --occ-lsp the server is started as editors start it, by `occ lsp`."""
import json
import os
import queue
import re
import shutil
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ARGS = [a for a in sys.argv[1:] if a != "--occ-lsp"]
VIA_OCC_LSP = "--occ-lsp" in sys.argv[1:]
OCC = os.path.abspath(ARGS[0]) if ARGS else str(ROOT / "bin" / ("occ.exe" if os.name == "nt" else "occ"))
TIMEOUT = 60
PASS = 0


class Client:
    def __init__(self, occ=None):
        cmd = [sys.executable, str(ROOT / "tools" / "lsp" / "occ_lsp.py"), "--occ", occ or OCC]
        if VIA_OCC_LSP and not occ:
            cmd = [OCC, "lsp"]
        self.proc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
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

    def send_raw(self, body):
        self.proc.stdin.write(b"Content-Length: %d\r\n\r\n" % len(body) + body)
        self.proc.stdin.flush()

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
    (d / "lib.oc").write_text("pub fn twice(a: i32) -> i32 {\n    return a * 2;\n}\nfn broken() {\n    print(w);\n}\n")
    app, uni, user = d / "app.oc", d / "uni.oc", d / "user.oc"
    for p in (app, uni, user):
        p.write_text("fn main() {\n    print(1);\n}\n")

    c = Client()
    caps = c.request("initialize", {"processId": os.getpid(), "rootUri": d.as_uri(), "capabilities": {}})
    check("initialize: full document sync", caps["capabilities"]["textDocumentSync"]["change"] == 1, caps)
    c.notify("initialized", {})

    # A malformed message gets an error reply, and the server keeps going (everything below).
    for what, body, code in (("not JSON", b"{bad}", -32700), ("not UTF-8", b"\xff\xfe\xfd\xfc", -32700),
                             ("JSON but not an object", b"[1, 2]", -32600), ("JSON null", b"null", -32600)):
        c.send_raw(body)
        m = c.wait(lambda m: "error" in m and m.get("id", 0) is None, "an error reply")
        check("a message that is %s: error %d" % (what, code), m["error"]["code"] == code, m)
    # A length the server will not allocate, or a negative one: a parse error, then the next frame.
    for what, value in (("far too large", b"99999999999"), ("negative", b"-5")):
        c.proc.stdin.write(b"Content-Length: " + value + b"\r\n\r\n")
        c.proc.stdin.flush()
        m = c.wait(lambda m: "error" in m and m.get("id", 0) is None, "an error reply")
        check("a Content-Length that is %s: error -32700" % what, m["error"]["code"] == -32700, m)

    # A file of the standard library may use names that programs cannot.
    for p in ("std/rand.oc", "std/sys/linux.oc"):
        lib = ROOT / p
        c.notify("textDocument/didOpen", {"textDocument": {"uri": lib.as_uri(), "languageId": "oc", "version": 1, "text": lib.read_text(encoding="utf-8")}})
        ds = c.diagnostics(lib.as_uri())
        check("%s has no errors" % p, ds == [], ds)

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

    navigation(c, d)
    completion(c, d)
    modules(c, d)
    rename(c, d)

    c.request("shutdown", None)
    c.notify("exit", None)
    rc = c.proc.wait(timeout=TIMEOUT)
    check("shutdown + exit: status 0", rc == 0, rc)
    print("%d LSP checks passed" % PASS)


GEO = """pub struct Point {
    x: i32,
    y: i32,
}
pub enum Shape { Dot, Line }
pub fn make(x: i32) -> Point {
    return Point { x: x, y: 2 };
}
pub fn add(a: i32, b: i32) -> i32 {
    return a + b;
}
pub struct Seg { from: Point, to: Point }
"""
NAV = """import "geo.oc";
struct Box { w: i32 }
fn main() {
    let p: Point = make(3);
    let s: Shape = Shape.Dot;
    print(p.x + p.y);
}
"""


def at(uri, line, character):
    return {"textDocument": {"uri": uri}, "position": {"line": line, "character": character}}


def place(loc):
    return (Path(loc["uri"]).name if "://" not in loc["uri"] else loc["uri"].rsplit("/", 1)[1],
            loc["range"]["start"]["line"], loc["range"]["start"]["character"])


def navigation(c, d):
    (d / "geo.oc").write_text(GEO)
    nav = (d / "nav.oc").as_uri()
    c.notify("textDocument/didOpen", {"textDocument": {"uri": nav, "languageId": "oc", "version": 1, "text": NAV}})
    check("navigation program checks clean", c.diagnostics(nav) == [], "diagnostics")

    outline = c.request("textDocument/documentSymbol", {"textDocument": {"uri": nav}})
    check("documentSymbol: this file's declarations, fields as children",
          [(s["name"], s["kind"], [k["name"] for k in s["children"]]) for s in outline]
          == [("Box", 23, ["w"]), ("main", 12, [])], outline)

    cases = [
        ("definition of a function in an imported file", (3, 19), ("geo.oc", 5, 7)),
        ("definition of a struct named in a type", (3, 11), ("geo.oc", 0, 11)),
        ("definition of a local", (5, 10), ("nav.oc", 3, 8)),
        ("definition of a field through a variable's type", (5, 12), ("geo.oc", 1, 4)),
        ("definition of an enum variant", (4, 25), ("geo.oc", 4, 17)),
    ]
    for name, (line, ch), want in cases:
        loc = c.request("textDocument/definition", at(nav, line, ch))
        check(name, loc is not None and place(loc) == want, loc)

    loc = c.request("textDocument/definition", at(nav, 0, 10))
    check("definition of an import: the file", loc is not None and loc["uri"].endswith("/geo.oc"), loc)

    refs = c.request("textDocument/references", dict(at(nav, 5, 12), context={"includeDeclaration": True}))
    got = sorted(place(r) for r in refs)
    check("references of Point.x: declaration, struct literal, p.x (not the parameter x)",
          got == [("geo.oc", 1, 4), ("geo.oc", 6, 19), ("nav.oc", 5, 12)], got)

    hover = c.request("textDocument/hover", at(nav, 3, 19))
    check("hover shows the signature", hover and "fn make(x: i32) -> Point" in hover["contents"]["value"], hover)

    # While the text does not parse, the last index still answers.
    c.notify("textDocument/didChange", {"textDocument": {"uri": nav, "version": 2},
                                        "contentChanges": [{"text": NAV + "fn broken( {\n"}]})
    check("a parse error is reported", len(c.diagnostics(nav)) == 1, "diagnostics")
    loc = c.request("textDocument/definition", at(nav, 3, 19))
    check("navigation keeps the last index while the text does not parse",
          loc is not None and place(loc) == ("geo.oc", 5, 7), loc)


def labels(items):
    return {i["label"] for i in (items["items"] if isinstance(items, dict) else items)}


def completion(c, d):
    nav = (d / "nav.oc").as_uri()
    c.notify("textDocument/didChange", {"textDocument": {"uri": nav, "version": 3}, "contentChanges": [{"text": NAV}]})
    check("navigation program checks clean again", c.diagnostics(nav) == [], "diagnostics")

    got = labels(c.request("textDocument/completion", at(nav, 5, 12)))
    check("completion after p.: the fields of p's struct", got == {"x", "y"}, got)
    got = labels(c.request("textDocument/completion", at(nav, 4, 25)))
    check("completion after Shape.: the enum's variants", got == {"Dot", "Line"}, got)
    got = labels(c.request("textDocument/completion", at(nav, 5, 10)))
    check("completion of a name: locals in scope, globals and keywords",
          {"p", "s", "make", "add", "main", "Point", "Box", "Shape", "let", "while", "unsafe", "write"} <= got, got)
    check("completion of a name: not another function's parameters, not fields",
          not ({"x", "a", "b", "w"} & got), got)
    got = labels(c.request("textDocument/completion", at(nav, 0, 8)))
    check("completion in an import: std modules and files next to the document",
          {"std/mem.oc", "std/str.oc", "geo.oc"} <= got and "nav.oc" not in got, got)

    sig = c.request("textDocument/signatureHelp", at(nav, 3, 24))
    check("signature help in make(: its signature, first parameter",
          sig and sig["signatures"][0]["label"] == "fn make(x: i32) -> Point" and sig["activeParameter"] == 0, sig)
    # Typing an unfinished call: the text does not parse, the last index answers.
    typing = NAV.replace("    print(p.x + p.y);", "    print(add(p.x, ")
    c.notify("textDocument/didChange", {"textDocument": {"uri": nav, "version": 4}, "contentChanges": [{"text": typing}]})
    c.diagnostics(nav)
    sig = c.request("textDocument/signatureHelp", at(nav, 5, 19))
    check("signature help after a comma: the second parameter",
          sig and sig["signatures"][0]["label"] == "fn add(a: i32, b: i32) -> i32" and sig["activeParameter"] == 1, sig)
    got = labels(c.request("textDocument/completion", at(nav, 5, 16)))
    check("completion after p. while the text does not parse", got == {"x", "y"}, got)

    chain = NAV.replace("    print(p.x + p.y);", "    let g: Seg = Seg { from: p, to: p };\n    print(g.from.x);")
    c.notify("textDocument/didChange", {"textDocument": {"uri": nav, "version": 5}, "contentChanges": [{"text": chain}]})
    check("a struct holding structs checks clean", c.diagnostics(nav) == [], "diagnostics")
    got = labels(c.request("textDocument/completion", at(nav, 6, 17)))
    check("completion after g.from.: through the field's type", got == {"x", "y"}, got)

    un_uri = (d / "unsafe_lsp.oc").as_uri()
    un_src = "unsafe fn raw_id(x: i32) -> i32 { return x; }\nfn main() { unsafe { print(raw_id(1)); } }\n"
    c.notify("textDocument/didOpen", {"textDocument": {"uri": un_uri, "languageId": "oc", "version": 1, "text": un_src}})
    check("unsafe program checks clean", c.diagnostics(un_uri) == [], "diagnostics")
    h_kw = c.request("textDocument/hover", at(un_uri, 1, 14))
    check("hover on unsafe keyword", h_kw and "unsafe" in h_kw["contents"]["value"], h_kw)
    wr_uri = (d / "write_lsp.oc").as_uri()
    wr_src = 'fn main() { write("a ", 1); print("b ", 2); }\n'
    c.notify("textDocument/didOpen", {"textDocument": {"uri": wr_uri, "languageId": "oc", "version": 1, "text": wr_src}})
    check("print with several values and write check clean", c.diagnostics(wr_uri) == [], "diagnostics")
    h_wr = c.request("textDocument/hover", at(wr_uri, 0, 14))
    check("hover on the built-in write", h_wr and "without ending the line" in h_wr["contents"]["value"], h_wr)
    c.notify("textDocument/didChange", {"textDocument": {"uri": wr_uri, "version": 2},
                                        "contentChanges": [{"text": "fn write(n: i64) { print(n); }\nfn main() { write(1); }\n"}]})
    check("a function named write checks clean", c.diagnostics(wr_uri) == [], "diagnostics")
    h_wr = c.request("textDocument/hover", at(wr_uri, 1, 14))
    check("hover on a function named write shows it", h_wr and "fn write(n: i64)" in h_wr["contents"]["value"], h_wr)
    h_fn = c.request("textDocument/hover", at(un_uri, 1, 29))
    check("hover on unsafe fn shows unsafe fn signature",
          h_fn and "unsafe fn raw_id(x: i32) -> i32" in h_fn["contents"]["value"], h_fn)


# web.oc and mail.oc declare the same names; app.oc uses one through a name, the other directly.
WEB = """pub struct Item { size: i32 }
pub enum Kind { Get, Post }
pub let LIMIT: i32 = 5;
pub fn make(n: i32) -> Item { return Item { size: helper(n) }; }
fn helper(n: i32) -> i32 { return n; }
"""
MAIL = """pub struct Item { text: string, back: *mut Item }
pub fn make(s: string) -> Item { return Item { text: s, back: (0).as(*mut Item) }; }
fn hidden() { }
"""
APP = """import "web.oc" as web;
import "mail.oc";
struct Box { item: web.Item, my_count: i32 }
fn helper(count: i32) -> i32 { return count + web.LIMIT; }
fn main() {
    let w: web.Item = web.make(1);
    let m: Item = make("a");
    let b: Box = Box { item: w, my_count: helper(2) };
    print(w.size + b.item.size + b.my_count);
    print(m.text);
    if web.Kind.Get == web.Kind.Post { print(web.LIMIT); }
}
"""


def modules(c, d):
    (d / "web.oc").write_text(WEB)
    (d / "mail.oc").write_text(MAIL)
    (d / "hub.oc").write_text('pub import "web.oc";\npub fn own() { }\n')
    app = (d / "app.oc").as_uri()

    def show(text, version):
        c.notify("textDocument/didChange", {"textDocument": {"uri": app, "version": version}, "contentChanges": [{"text": text}]})
        return c.diagnostics(app)

    c.notify("textDocument/didOpen", {"textDocument": {"uri": app, "languageId": "oc", "version": 1, "text": APP}})
    check("a program with a named import checks clean", c.diagnostics(app) == [], "diagnostics")
    for name, (line, ch), want in [
        ("definition of web.make: the one in web.oc", (5, 28), ("web.oc", 3, 7)),
        ("definition of make: the one in mail.oc", (6, 18), ("mail.oc", 1, 7)),
        ("definition of web.Item", (5, 17), ("web.oc", 0, 11)),
        ("definition of Item", (6, 11), ("mail.oc", 0, 11)),
        ("definition of web: the import", (5, 12), ("app.oc", 0, 19)),
        ("definition of web.LIMIT", (3, 52), ("web.oc", 2, 8)),
        ("definition of web.Kind.Post", (10, 34), ("web.oc", 1, 21)),
        ("definition of w.size: a field of web.Item", (8, 13), ("web.oc", 0, 18)),
        ("definition of b.item.size: through a field of this file", (8, 26), ("web.oc", 0, 18)),
        ("definition of m.text: a field of the other Item", (9, 13), ("mail.oc", 0, 18)),
        ("definition of helper: this file's, not web.oc's", (7, 44), ("app.oc", 3, 3)),
    ]:
        loc = c.request("textDocument/definition", at(app, line, ch))
        check(name, loc is not None and place(loc) == want, loc)
    refs = c.request("textDocument/references", dict(at(app, 6, 11), context={"includeDeclaration": True}))
    got = sorted(place(r) for r in refs)
    check("references of Item: also in *mut Item, and none of web.Item",
          got == [("app.oc", 6, 11)] + [("mail.oc", n, m.start()) for n, l in enumerate(MAIL.split("\n"))
                                        for m in re.finditer("Item", l)], got)
    hover = c.request("textDocument/hover", at(app, 5, 23))
    check("hover on the name of an import", hover and 'import "web.oc" as web' in hover["contents"]["value"], hover)

    def complete(line, ch):
        return labels(c.request("textDocument/completion", at(app, line, ch)))

    got = complete(5, 26)
    check("completion after web.: its public names", got == {"Item", "Kind", "LIMIT", "make"}, got)
    got = complete(10, 16)
    check("completion after web.Kind.: the variants", got == {"Get", "Post"}, got)
    got = complete(8, 12)
    check("completion after w.: the fields of web.Item", got == {"size"}, got)
    got = complete(8, 26)
    check("completion after b.item.: through a field", got == {"size"}, got)
    got = complete(9, 12)
    check("completion after m.: the fields of the other Item", got == {"text", "back"}, got)
    got = complete(9, 10)
    check("completion of a name: public names of plain imports and of this file, names of imports",
          {"web", "Item", "make", "helper", "Box", "w", "m", "b"} <= got, got)
    check("completion of a name: nothing private to other files, nothing behind a named import",
          not ({"hidden", "Kind", "LIMIT", "arena_mmap"} & got), got)
    sig = c.request("textDocument/signatureHelp", at(app, 5, 31))
    check("signature help in web.make(", sig and sig["signatures"][0]["label"] == "fn make(n: i32) -> Item", sig)
    sig = c.request("textDocument/signatureHelp", at(app, 6, 24))
    check("signature help in make(", sig and sig["signatures"][0]["label"] == "fn make(s: string) -> Item", sig)
    hub = 'import "hub.oc" as hub;\nfn main() { hub.own(); print(hub.make(1).size); }\n'
    check("a file that passes names on checks clean", show(hub, 2) == [], "diagnostics")
    got = complete(1, 16)
    check("completion after hub.: also what hub.oc passes on", got == {"own", "Item", "Kind", "LIMIT", "make"}, got)
    ds = show(APP.replace("web.make(1)", "web.helper(1)").replace('make("a")', "hidden()"), 3)
    check("two errors about names at once", len(ds) == 2 and all("is private to" in x["message"] for x in ds), ds)
    loc = c.request("textDocument/definition", at(app, 5, 28))
    check("definition of a private name: there, although it is an error", loc is not None and place(loc) == ("web.oc", 4, 3), loc)
    got = show("""import "web.oc";
enum Bad { Empty, Full }
fn find(n: i32) -> Item!Bad { if n == 0 { return Err(Bad.Empty); } return Ok(make(n)); }
fn use(p: *mut Item) -> i32!Bad {
    let f = try find(1);
    unsafe { print((p + 1).size); }
    match find(2) { Ok(v) => { print(v.size); } Err(e) => { match e { Bad.Full => { } Bad.Empty => { } } } }
    return Ok(f.size);
}
""", 4)
    check("a program with errors as values checks clean", got == [], got)
    for name, (line, ch) in [("f = try find()", (7, 16)), ("(p + 1)", (5, 28)), ("v in Ok(v)", (6, 40))]:
        loc = c.request("textDocument/definition", at(app, line, ch))
        check("definition of a field of " + name, loc is not None and place(loc) == ("web.oc", 0, 18), loc)
    got = complete(6, 39)
    check("completion after v. in Ok(v)", got == {"size"}, got)
    hover = c.request("textDocument/hover", at(app, 6, 53))
    check("hover on e in Err(e): its enum", hover and "let e: Bad" in hover["contents"]["value"], hover)
    # Through generics: each T is what stands for it, also if its name comes from another file.
    (d / "box.oc").write_text("pub struct Box<T> { v: T, all: [2]T }\npub struct Pair<A, B> { first: A, second: B }\n"
                              "pub fn wrap<T>(x: T) -> Box<T> { return Box<T> { v: x, all: [x, x] }; }\n"
                              "pub struct Leaf { green: i32 }\npub struct Deep<T> { inner: Box<T>, leaf: Box<Leaf> }\n")
    got = show("""import "box.oc";
import "web.oc" as web;
struct Item { name: string }
fn main() {
    let a: Box<web.Item> = wrap<web.Item>(web.make(1));
    let p: Pair<Item, Box<web.Item>> = Pair<Item, Box<web.Item>> { first: Item { name: "x" }, second: a };
    print(a.v.size + p.second.v.size + wrap<web.Item>(a.v).all[1].size);
    let q = p.second;
    for x in q.all { print(x.size); }
    print(p.first.name);
}
""", 5)
    check("a program with generics checks clean", got == [], got)
    for name, (line, ch), want in [("a.v", (6, 14), ("web.oc", 0, 18)), ("p.second.v", (6, 32), ("web.oc", 0, 18)),
                                   ("wrap(...).all[1]", (6, 67), ("web.oc", 0, 18)), ("x of q.all", (8, 30), ("web.oc", 0, 18)),
                                   ("p.first", (9, 18), ("app.oc", 2, 14))]:
        loc = c.request("textDocument/definition", at(app, line, ch))
        check("definition of a field of " + name, loc is not None and place(loc) == want, loc)
    for name, (line, ch), want in [("a.v.", (6, 14), {"size"}), ("p.second.v.", (6, 32), {"size"}), ("p.first.", (9, 18), {"name"}),
                                   ("p.second.", (6, 30), {"v", "all"})]:
        got = complete(line, ch)
        check("completion after " + name, got == want, got)
    q_hover = c.request("textDocument/hover", at(app, 7, 8))
    # A name in a type means what it does in the file that has the type: this Box and Leaf are others.
    got = show("""import "box.oc" as lib;
struct Box { wrong: i32 }
struct Leaf { wrong: i32 }
struct Item { name: string }
fn look(d: *lib.Deep<Item>) {
    print(d.inner.v.name);
    print(d.leaf.v.green);
}
fn main() { let b: Box = Box { wrong: 1 }; let l: Leaf = Leaf { wrong: 2 }; print(b.wrong + l.wrong); }
""", 6)
    check("a program with other structs of the same names checks clean", got == [], got)
    for name, (line, ch), want in [("d.inner.", (5, 18), {"v", "all"}), ("d.inner.v.", (5, 20), {"name"}),
                                   ("d.leaf.", (6, 17), {"v", "all"}), ("d.leaf.v.", (6, 19), {"green"})]:
        got = complete(line, ch)
        check("completion after " + name, got == want, got)
    hover = q_hover
    check("hover on q: its type with names", hover and "let q: Box<Item>" in hover["contents"]["value"], hover)
    show("fn main() {" + "{}" * 20000 + "}\n", 7)
    got = c.request("textDocument/documentSymbol", {"textDocument": {"uri": app}})
    check("an index of a function with 20,000 blocks", [s["name"] for s in got] == ["main"], got)


def rename(c, d):
    app = (d / "app.oc").as_uri()
    c.notify("textDocument/didChange", {"textDocument": {"uri": app, "version": 8}, "contentChanges": [{"text": APP}]})
    check("back to the program that checks clean", c.diagnostics(app) == [], "diagnostics")

    def ask(method, line, ch, **more):
        c.next_id += 1
        c.send({"id": c.next_id, "method": "textDocument/" + method, "params": dict(at(app, line, ch), **more)})
        return c.wait(lambda m: m.get("id") == c.next_id, method)

    def renamed(line, ch, new):
        lines = APP.split("\n")
        for e in ask("rename", line, ch, newName=new)["result"]["changes"][app]:
            a, b = e["range"]["start"], e["range"]["end"]
            lines[a["line"]] = lines[a["line"]][:a["character"]] + e["newText"] + lines[a["line"]][b["character"]:]
        return "\n".join(lines)

    got = ask("prepareRename", 7, 45)["result"]
    check("prepareRename: the name and its place", got == {"placeholder": "helper", "range":
          {"start": {"line": 7, "character": 42}, "end": {"line": 7, "character": 48}}}, got)
    got = renamed(7, 45, "assist")
    check("rename a private function: this file's only", got == APP.replace("helper", "assist"), got)
    got = renamed(5, 23, "www")
    check("rename an import: the name of it and in front of every dot",
          got == APP.replace("as web;", "as www;").replace("web.", "www.").replace('"www.oc"', '"web.oc"'), got)
    got = renamed(2, 32, "n")
    check("rename a field of a private struct", got == APP.replace("my_count", "n"), got)
    got = renamed(5, 9, "first")
    check("rename a local variable", got == APP.replace("let w:", "let first:").replace("item: w,", "item: first,").replace("print(w.", "print(first."), got)
    for name, (line, ch), new, why in [
        ("a public name of another file", (6, 18), "build", "is declared in mail.oc"),
        ("a name that is taken by an import", (7, 45), "make", "another meaning"),
        ("a name that hides another one", (5, 9), "m", "another meaning"),
        ("a keyword", (5, 9), "match", "cannot be a name"),
        ("not a name", (5, 9), "a b", "cannot be a name"),
        ("_, which stands for no name", (5, 9), "_", "cannot be a name"),
        ("main", (4, 4), "start", "the program starts at main"),
    ]:
        got = ask("rename", line, ch, newName=new)
        check("rename refuses " + name, why in got.get("error", {}).get("message", ""), got)
    two = "extern fn later(n: i32) -> i32;\nfn main() { print(later(1)); }\nfn later(n: i32) -> i32 { return n; }\n"
    c.notify("textDocument/didChange", {"textDocument": {"uri": app, "version": 9}, "contentChanges": [{"text": two}]})
    c.diagnostics(app)
    got = ask("rename", 1, 20, newName="after")
    got = sorted((e["range"]["start"]["line"], e["range"]["start"]["character"]) for e in got["result"]["changes"][app])
    check("rename a function that an extern fn announces: there too", got == [(0, 10), (1, 18), (2, 3)], got)
    web = (d / "web.oc").as_uri()
    c.notify("textDocument/didOpen", {"textDocument": {"uri": web, "languageId": "oc", "version": 1, "text": WEB}})
    c.diagnostics(web)
    c.next_id += 1
    c.send({"id": c.next_id, "method": "textDocument/prepareRename", "params": at(web, 3, 8)})
    got = c.wait(lambda m: m.get("id") == c.next_id, "prepareRename")
    check("rename refuses a public name in its own file", "is public" in got.get("error", {}).get("message", ""), got)

    # During `occ update`, say, there is no compiler for a moment.
    lone = Client(str(d / "no-occ"))
    lone.request("initialize", {"processId": os.getpid(), "rootUri": d.as_uri(), "capabilities": {}})
    lone.notify("textDocument/didOpen", {"textDocument": {"uri": app, "languageId": "oc", "version": 1, "text": APP}})
    lone.send({"id": 100, "method": "textDocument/rename", "params": dict(at(app, 7, 45), newName="assist")})
    got = lone.wait(lambda m: m.get("id") == 100, "rename")
    check("rename without a compiler: refused, with the reason", "could not run" in got.get("error", {}).get("message", ""), got)
    check("and the server goes on", lone.request("textDocument/documentSymbol", {"textDocument": {"uri": app}}) == [], "no answer")
    lone.request("shutdown", None)
    lone.notify("exit", None)
    lone.proc.wait(timeout=TIMEOUT)


if __name__ == "__main__":
    main()
