"""Random stack-borrow programs for the escape checker (#146 phase 2), with their ground truth.

main holds three targets that live for the whole function: b (struct FzB { v: *u8 }), t (*u8)
and s (struct FzS { s: string }). Each action stores a reference to a local or to a temporary
(&x, a slice of an array, a part of a struct, directly or behind a call's pointer) into one of
them, along one of several paths: an assignment, a field store, a helper that stores through its
parameter, through a local alias of it, through a pointer it returns, a generic helper, a store
inside a loop, or a producer function whose own local dies when it returns; possibly by way of a
local struct, filled by a helper, through a pointer to it or by copying another. Other actions
keep the reference in something that dies with the local, or read a target after a call that
overwrites the stack (fz_smash).

Another action calls a function that returns an address or stores it for its caller: that of a
parameter, whatever its type, or of something behind a pointer, which leads to a local of the
function or to the caller's data (#217). And one stores a reference, to a local or to memory of
an arena of an inner block, in the node of a list that a pointer has walked to.

Ground truth comes from the model, not from running the program:
  ESCAPE  some store puts a reference into a target that outlives the local (an inner block's
          local or a producer's local into main's b, t or s), or a function hands out an address
          in its own frame. The checker is flow-insensitive
          by design (docs/checkers.html, E2), so a store under a false condition counts too.
  SAFE    no such store. Then every read is of a live local, and the model knows what it
          prints: the second oracle, checked on both backends.
"""

import random
import re

SAFE, ESCAPE = "safe", "escape"
TARGETS = ("b", "t", "s")

HELPERS = {
    "fz_keep": "fn fz_keep(h: *mut FzB, v: *u8) { h.v = v; }",
    "fz_keep_alias": "fn fz_keep_alias(h: *mut FzB, v: *u8) {\n    let c: *mut FzB = h;\n    c.v = v;\n}",
    "fz_slot": "fn fz_slot(h: *mut FzB) -> *mut *u8 { return &mut h.v; }",
    "fz_keep_slot": "fn fz_keep_slot(h: *mut FzB, v: *u8) {\n    let sl: *mut *u8 = fz_slot(h);\n    *sl = v;\n}",
    "fz_keep_g": "fn fz_keep_g<T>(h: *mut FzB, v: *u8, x: T) { h.v = v; }",
    "fz_set": "fn fz_set(o: *mut *u8, v: *u8) { *o = v; }",
    "fz_keep_s": "fn fz_keep_s(h: *mut FzS, v: string) { h.s = v; }",
    "fz_copy": "fn fz_copy(o: *mut FzB, v: *FzB) { *o = *v; }",
    "fz_copy_s": "fn fz_copy_s(o: *mut FzS, v: *FzS) { o.s = v.s; }",
    "fz_get": "fn fz_get(h: *FzB) -> *u8 { return h.v; }",
    "fz_get_s": "fn fz_get_s(h: *FzS) -> string { return h.s; }",
    "fz_mk": "fn fz_mk(v: u8) -> FzC { return FzC { x: v, a: [v, v] }; }",
    "fz_id": "fn fz_id(c: *mut FzC) -> *mut FzC { return c; }",
    "fz_same": "fn fz_same<T>(p: T) -> T { return p; }",
    "fz_into": "fn fz_into<T>(o: *mut *T, p: *T) { *o = p; }",
    "fz_put": "fn fz_put(n: *mut FzL, v: *u8) { n.v = v; }",
    "fz_last": "fn fz_last(l: *mut FzL) -> *mut FzL {\n    let mut c: *mut FzL = l;\n    while c.next != (0).as(*mut FzL) { c = c.next; }\n    return c;\n}",
    "fz_skip": "fn fz_skip(p: *mut *mut FzL) { *p = (*p).next; }",
    "fz_end": "fn fz_end(p: *mut *mut FzL) { while (*p).next != (0).as(*mut FzL) { fz_skip(p); } }",
    "fz_put_nested": "fn fz_put_nested(n: *mut FzN, v: *u8) { n.b.v = v; }",
    "fz_smash": "fn fz_smash() -> u64 {\n    let mut junk: [512]u8 = [0];\n    let mut i: usize = 0;\n    let mut sum: u64 = 0;\n    while i < 512 {\n        junk[i] = 238;\n        sum = sum + junk[i].as(u64);\n        i = i + 1;\n    }\n    return sum;\n}",
}
HELPER_DEPS = {"fz_keep_slot": ["fz_slot"], "fz_end": ["fz_skip"]}

# How a reference `ref` (to a u8 local, or a slice for target s) is stored into target `tgt`,
# where `h` names the target: "b", "t", "s" in main, or the pointer parameters in a producer.
PATHS = {
    "b": ["field", "keep", "alias", "slot", "slot_here", "generic"],
    "t": ["assign", "out"],
    "s": ["field_s", "keep_s"],
}


def store_line(tgt, path, ref, in_producer, k=0):
    """One line storing ref into target tgt along path (k names any local it declares). In a
    producer, b, t and s are pointers."""
    amp = "" if in_producer else "&mut "
    if tgt == "b":
        return {
            "field": "b.v = %s;" % ref,
            "keep": "fz_keep(%sb, %s);" % (amp, ref),
            "alias": "fz_keep_alias(%sb, %s);" % (amp, ref),
            "slot": "fz_keep_slot(%sb, %s);" % (amp, ref),
            # through a pointer the caller gets back from fz_slot
            "slot_here": "let sl%d: *mut *u8 = fz_slot(%sb); *sl%d = %s;" % (k, amp, k, ref),
            "generic": "fz_keep_g<i32>(%sb, %s, 0);" % (amp, ref),
        }[path]
    if tgt == "t":
        if path == "assign":
            return ("*t = %s;" if in_producer else "t = %s;") % ref
        return "fz_set(%st, %s);" % (amp, ref)
    return {"field_s": "s.s = %s;" % ref, "keep_s": "fz_keep_s(%ss, %s);" % (amp, ref)}[path]


# How a function hands out the reference # of type *@: it returns it, or stores it in *o.
RETURNS = [
    "return #;",
    "let r = #; return r;",
    "let r: *@ = #; let w = r; return w;",
    "let r = (#).as(*@); return r;",
    "let mut r: *@ = d; r = #; return r;",
    "let mut r: *@ = d; r = (#).as(*@); return r;",
    "let mut r: *@ = d; if true { r = #; } return r;",
    "let mut r: *@ = d; let mut i: i32 = 0; while i < 2 { r = #; i = i + 1; } return r;",
    "return fz_same<*@>(#);",
    "let r = fz_same<*@>(#); return r;",
    "let h: FzR<@> = FzR<@> { r: # }; return h.r;",
    "let mut h: FzR<@> = FzR<@> { r: d }; h.r = #; let r = h.r; return r;",
]
STORES = ["*o = #; return d;", "let r = #; *o = r; return d;", "fz_into<@>(o, #); return d;",
          "let w = o; let r = #; *w = r; return d;"]
# The same reference, only used while the function runs.
INSIDE = ["return *(#);", "let r = #; return *r;", "let r = #; let w = r; let y: @ = *w; return y;",
          "return *fz_same<*@>(#);", "let h: FzR<@> = FzR<@> { r: # }; return *h.r;"]
# Type of a parameter: (main's variable y%d with the value %d, the argument, how to print *r).
PARAMS = {
    "u8": ("let y%d: u8 = %d;", "y%d", "*%s"),
    "FzC": ("let y%d: FzC = fz_mk(%d);", "y%d", "%s.x"),
    "[]i32": ("let y%d: [2]i32 = [0, %d];", "y%d[0..2]", "(*%s)[1]"),
    "string": ("let y%d: [2]u8 = [65, %d];", "y%d[1..2]", "(*%s)[0]"),
    "*u8": ("let y%d: u8 = %d;", "&y%d", "**%s"),
    "*mut u8": ("let mut y%d: u8 = %d;", "&mut y%d", "**%s"),
    "*FzC": ("let y%d: FzC = fz_mk(%d);", "&y%d", "(*%s).x"),
}
# A pointer q to something in the function's own frame, made from v: (type, set-up, what is behind q).
OWN = [("u8", "let mut c: FzC = fz_mk(7); " + q, ["q.x", "q.a[1]", "(*q).x"]) for q in (
           "let q = &mut c;", "let q: *mut FzC = fz_id(&mut c);", "let n: FzH = FzH { c: &mut c }; let q = n.c;")] + [
       ("u8", "let mut c: FzC = fz_mk(7); let q: FzH = FzH { c: &mut c };", ["q.c.x", "q.c.a[1]"]),
       ("i32", "let a: [2]i32 = [7, 8]; let q: []i32 = a[0..2];", ["q[1]"]),
       ("i32", "let a: [2]i32 = [7, 8]; let n: []i32 = a[0..2]; let q = &n;", ["(*q)[1]"])]
# A parameter p that leads to the caller's data: (type of the data, of p, main's variables, argument, places).
CALLERS = [
    ("u8", "*FzC", "let y%d: FzC = fz_mk(%d);", "&y%d", ["p.x", "p.a[1]", "(*p).x"]),
    ("u8", "*mut FzC", "let mut y%d: FzC = fz_mk(%d);", "&mut y%d", ["p.x", "p.a[1]", "fz_id(p).x"]),
    ("u8", "**FzC", "let z%d: FzC = fz_mk(%d); let y%d: *FzC = &z%d;", "&y%d", ["(*p).x", "(**p).a[1]"]),
    ("u8", "*FzH", "let mut z%d: FzC = fz_mk(%d); let y%d: FzH = FzH { c: &mut z%d };", "&y%d", ["p.c.x", "p.c.a[1]"]),
    ("i32", "[]i32", "let y%d: [2]i32 = [0, %d];", "y%d[0..2]", ["p[1]"]),
    ("i32", "*[2]i32", "let y%d: [2]i32 = [0, %d];", "&y%d", ["(*p)[1]"]),
]


NULL = "(0).as(*mut FzL)"
# How v is stored in the second node of list l, o being its v: in a function, or where l is &mut of the first.
WALKS = [
    "let mut c: *mut FzL = l; while c.next != %s { c = c.next; } c.v = v;" % NULL,
    "let mut c: *mut FzL = l; if c.next != %s { c = c.next; } c.v = v;" % NULL,
    "let mut c: *mut FzL = l; if l.next != %s { c = l.next; } let h = &mut c.v; *h = v;" % NULL,
    "let c: *mut FzL = fz_last(l); c.v = v;",
    "let mut w: *mut *u8 = &mut l.v; if v != l.v { w = &mut l.next.v; } *w = v;",
    "let mut c: *mut FzL = l; fz_skip(&mut c); c.v = v;",
    "let mut c: *mut FzL = l; let p: *mut *mut FzL = &mut c; fz_end(p); fz_put(c, v);",
]
# These are rejected in safe programs too: a pointer read from a field counts as leading anywhere.
STRICT_WALKS = [
    "let mut c = l; while c.next != %s { let n = c.next; c = n; } c.v = v;" % NULL,
    "let mut c: *mut FzL = l; c = l.next; fz_put(c, v);",
    "l.next.v = v;",
]


def helpers_of(line):
    names = [n for n in HELPERS if n + "(" in line or n + "<" in line]
    for n in list(names):
        names += HELPER_DEPS.get(n, [])
    return names


def read_line(tgt):
    return {"b": "print(*b.v);", "t": "print(*t);", "s": "print(s.s);"}[tgt]


class Action:
    """lines: source lines of main; funcs: extra functions; escape: does it store a reference
    into a target that outlives its local; run(state, out): its effect when it runs."""
    def __init__(self, lines, funcs=(), escape=False, run=None, nested=False):
        self.lines, self.funcs, self.escape, self.nested = list(lines), list(funcs), escape, nested
        self._run = run

    def run(self, st, out):
        if self._run:
            self._run(st, out)


class Gen:
    def __init__(self, rng):
        self.rng = rng
        self.n = 0

    def fresh(self):
        self.n += 1
        return self.n

    def value(self, tgt):
        """A value for a new local: a byte for b and t, two letters for s."""
        if tgt == "s":
            c = self.rng.randrange(65, 91)
            return c, "%s%s" % (chr(c), chr(c))
        v = self.rng.randrange(3, 200)
        return v, str(v)

    def local(self, k, tgt, v, temporary=True):
        """(declaration, reference) of local k holding v, or of a temporary made from it, which
        lives as long as the block."""
        way = self.rng.random()
        if way < 0.5 or (way >= 0.75 and not temporary):
            if tgt == "s":
                return "let a%d: [2]u8 = [%d, %d];" % (k, v, v), "a%d[0..2]" % k
            return "let x%d: u8 = %d;" % (k, v), "&x%d" % k
        part = "%s.a[0..2]" if tgt == "s" else self.rng.choice(["&%s.x", "&%s.a[1]"])
        if way < 0.75:
            place = self.rng.choice(["fz_id(&mut c%d)", "(&mut c%d)", "(*fz_id(&mut c%d))"]) % k
            return "let mut c%d: FzC = fz_mk(%d);" % (k, v), part % place
        temp = self.rng.choice(["fz_mk(x%d)", "FzC { x: x%d, a: [x%d, x%d] }"])
        return "let x%d: u8 = %d;" % (k, v), part % (temp % ((k,) * temp.count("%")))

    def through(self, tgt, ref):
        """(lines, reference): ref, or the same reference read back from a local struct that a
        helper, a pointer or a copy put it into."""
        if self.rng.random() < 0.6:
            return [], ref
        k = self.fresh()
        t, f, keep, copy, get, none = ("FzS", "s", "fz_keep_s", "fz_copy_s", "fz_get_s", '""') if tgt == "s" else \
                                      ("FzB", "v", "fz_keep", "fz_copy", "fz_get", "(0).as(*u8)")
        h, q, x = "lh%d" % k, "lq%d" % k, "lx%d" % k
        lines = ["let mut %s: %s = %s { %s: %s };" % (h, t, t, f, none)]
        lines += self.rng.choice([
            ["%s.%s = %s;" % (h, f, ref)],
            ["%s(&mut %s, %s);" % (keep, h, ref)],
            ["let %s: *mut %s = &mut %s;" % (q, t, h), "%s.%s = %s;" % (q, f, ref)],
            ["let %s: *mut %s = &mut %s;" % (q, t, h), "%s(%s, %s);" % (keep, q, ref)],
            ["let %s: %s = %s { %s: %s };" % (x, t, t, f, ref), "%s(&mut %s, &%s);" % (copy, h, x)],
        ])
        return lines, self.rng.choice(["%s.%s" % (h, f), "%s(&%s)" % (get, h)])

    def set_target(self, tgt, shown):
        def run(st, out):
            st[tgt] = shown
        return run

    def escape_block(self):
        """if c { let x = v; <store &x into a main target> }: an inner local into an outer target."""
        k = self.fresh()
        tgt = self.rng.choice(TARGETS)
        path = self.rng.choice(PATHS[tgt])
        v, shown = self.value(tgt)
        decl, ref = self.local(k, tgt, v)
        cond = self.rng.choice(["true", "false"])
        way, ref = self.through(tgt, ref)
        lines = ["if %s {" % cond, "    " + decl] + ["    " + l for l in way] + ["    " + store_line(tgt, path, ref, False, k), "}"]
        return Action(lines, escape=True)

    def escape_loop(self):
        k = self.fresh()
        tgt = self.rng.choice(TARGETS)
        path = self.rng.choice(PATHS[tgt])
        v, _ = self.value(tgt)
        decl, ref = self.local(k, tgt, v)
        n = self.rng.choice([0, 1, 2])
        way, ref = self.through(tgt, ref)
        body = [decl] + way + [store_line(tgt, path, ref, False, k)]
        if self.rng.random() < 0.5:
            body.insert(self.rng.randrange(len(body) + 1), self.loop_exit()[0])
        return Action(self.loop(k, n, body), escape=True)

    def loop(self, k, n, body):
        return ["let mut i%d: i32 = 0;" % k, "while i%d < %d {" % (k, n), "    i%d = i%d + 1;" % (k, k)] + \
               ["    " + l for l in body] + ["}"]

    def loop_exit(self):
        """(line, it is taken, it is a break)"""
        cond, kind = self.rng.choice(["true", "false"]), self.rng.choice(["break", "continue"])
        return "if %s { %s; }" % (cond, kind), cond == "true", kind == "break"

    def loop_same_scope(self):
        """A local of main (a temporary would be the loop's) stored in a loop that may be left
        before the store, or after it."""
        k = self.fresh()
        tgt = self.rng.choice(TARGETS)
        path = self.rng.choice(PATHS[tgt])
        v, shown = self.value(tgt)
        decl, ref = self.local(k, tgt, v, temporary=False)
        n = self.rng.choice([0, 1, 2])
        line, taken, _ = self.loop_exit()
        store = store_line(tgt, path, ref, False, k)
        first = self.rng.random() < 0.5
        stored = n > 0 and not (first and taken)
        return Action([decl] + self.loop(k, n, [line, store] if first else [store, line]),
                      run=self.set_target(tgt, shown) if stored else None)

    def loop_inner_holder(self):
        """A holder made anew in each iteration, which break and continue end early."""
        inner = self.inner_holder()
        n = self.rng.choice([0, 1, 2])
        line, taken, leaves = self.loop_exit()
        first = self.rng.random() < 0.5
        k = self.fresh()

        def run(st, out):
            times = 0 if first and taken else min(n, 1) if taken and leaves else n
            for _ in range(times):
                inner.run(st, out)
        return Action(self.loop(k, n, [line] + inner.lines if first else inner.lines + [line]), run=run)

    def same_scope(self):
        """A local of main itself: it lives as long as the targets."""
        k = self.fresh()
        tgt = self.rng.choice(TARGETS)
        path = self.rng.choice(PATHS[tgt])
        v, shown = self.value(tgt)
        decl, ref = self.local(k, tgt, v)
        way, ref = self.through(tgt, ref)
        return Action([decl] + way + [store_line(tgt, path, ref, False, k)], run=self.set_target(tgt, shown))

    def producer(self, escape):
        """fz_prodN(&mut b, &mut t, &mut s, &g1): stores its own local (escape) or p (safe)."""
        k = self.fresh()
        tgt = self.rng.choice(TARGETS)
        path = self.rng.choice(PATHS[tgt])
        name = "fz_prod%d" % k
        body = []
        if escape:
            v, _ = self.value(tgt)
            decl, ref = self.local(k, tgt, v)
            body.append(decl)
            shown = None
        elif tgt == "s":
            ref, shown = "\"pq\"", "pq"
        else:
            ref, shown = "p", "2"
        way, ref = self.through(tgt, ref)
        body += way + [store_line(tgt, path, ref, True, k)]
        func = "fn %s(b: *mut FzB, t: *mut *u8, s: *mut FzS, p: *u8) {\n%s}" % (
            name, "".join("    %s\n" % l for l in body))
        call = "%s(&mut b, &mut t, &mut s, &g1);" % name
        return Action([call], funcs=[func], escape=escape,
                      run=None if escape else self.set_target(tgt, shown))

    def inner_holder(self):
        """A holder that dies with the local: no escape, and its read prints the local."""
        k = self.fresh()
        v, shown = self.value("b")
        path = self.rng.choice(PATHS["b"])
        line = store_line("b", path, "&x%d" % k, False, k).replace("&mut b,", "&mut bl%d," % k).replace("&mut b)", "&mut bl%d)" % k).replace("b.v =", "bl%d.v =" % k)
        lines = ["if true {", "    let x%d: u8 = %d;" % (k, v), "    let mut bl%d: FzB = FzB { v: &g0 };" % k,
                 "    " + line, "    print(*bl%d.v);" % k, "}"]

        def run(st, out):
            out.append(shown)
        return Action(lines, run=run)

    def address(self, escape):
        """fz_adrN: hands out an address in its own frame (escape), or in its caller's data, or
        uses one in its own frame only while it runs."""
        k = self.fresh()
        v = self.rng.randrange(3, 100)
        setup, param = "", None
        if self.rng.random() < (0.6 if escape else 0.3):  # the parameter itself
            typ = self.rng.choice(list(PARAMS))
            decl, arg, shown = PARAMS[typ]
            param, ref = "x: " + typ, self.rng.choice(["&x", "&x", "&(x)"])
        elif escape:
            typ, setup, places = self.rng.choice(OWN)
            decl, arg, shown = PARAMS["u8"]
            param, ref = "x: u8", "&" + self.rng.choice(places)
        else:
            typ, of, decl, arg, places = self.rng.choice(CALLERS)
            shown = "*%s"
            param, place = "p: " + of, self.rng.choice(places)
            if self.rng.random() < 0.4:
                setup, place = "let q = p;", place.replace("p", "q", 1)
            ref = "&" + place
        decl %= (k, v) if decl.count("%d") == 2 else (k, v, k, k)
        arg %= k
        inside = not escape and param.startswith("x")
        body = self.rng.choice(INSIDE if inside else RETURNS + STORES).replace("#", ref).replace("@", typ)
        rest = "" if inside else ", d: *%s, o: *mut *%s" % (typ, typ)
        func = "fn fz_adr%d(%s%s) -> %s%s {\n    %s%s\n}" % (
            k, param, rest, "" if inside else "*", typ, self.reuse(setup + body) + (setup + " " if setup else ""), body)
        lines = [decl]
        if inside:
            lines += ["let w%d = fz_adr%d(%s);" % (k, k, arg), "let r%d = &w%d;" % (k, k)]
        else:
            lines += ["let d%d: %s = %s;" % (k, typ, arg if typ in PARAMS and param.startswith("x: " + typ) else "0"),
                      "let mut o%d: *%s = &d%d;" % (k, typ, k),
                      "let r%d = fz_adr%d(%s, &d%d, &mut o%d);" % (k, k, arg, k, k)]
        lines += ["let _ = fz_smash();", "print(%s);" % (shown % ("o%d" % k if "*o =" in body or "(o," in body or "*w =" in body else "r%d" % k))]
        return Action(lines, funcs=[func], escape=escape, run=None if escape else lambda st, out: out.append(str(v)))

    def walk(self, escape):
        """A list of two nodes. The second gets a reference to a local, or to memory of an arena,
        of the inner block that the first is in. escape: the second node is outside that block."""
        k = self.fresh()
        v, shown = self.value("b")
        way = self.rng.choice(WALKS + STRICT_WALKS if escape else WALKS)
        way = self.reuse(way) + way
        outer = "let mut q%d: FzL = FzL { v: &g0, next: %s };" % (k, NULL)
        head = "let mut h%d: FzL = FzL { v: &g0, next: &mut q%d };" % (k, k)
        kind = self.rng.choice(["local", "arena", "made"] if escape else ["local", "arena"])
        body, funcs, end = [], [], []
        if kind == "local":
            body.append("let x%d: u8 = %d;" % (k, v))
            ref = "&x%d" % k
        else:
            body.append("let mut a%d: Arena = arena_init(4096);" % k)
            end.append("arena_deinit(&mut a%d);" % k)
            ref = "y%d" % k
            if kind == "arena":
                body.append("let y%d: *mut u8 = arena_new<u8>(&mut a%d); *y%d = %d;" % (k, k, k, v))
        read = "print(*q%d.v);" % k
        if kind == "made":  # the function allocates what it stores
            to, arg = self.rng.choice([("l.v = v;", "&mut q%d" % k), ("l.v = v;", "h%d.next" % k), (way, "&mut h%d" % k)])
            funcs.append("fn fz_walk%d(l: *mut FzL, a: *mut Arena) {\n    let v: *mut u8 = arena_new<u8>(a); *v = %d;\n    %s\n}" % (k, v, to))
            store = "fz_walk%d(%s, &mut a%d);" % (k, arg, k)
        elif escape and self.rng.random() < 0.5:
            first = self.rng.choice(["", "l = l.next; l.v = v;"])
            funcs.append("fn fz_walk%d(l: *mut FzL, v: *u8) {\n    %s\n}" % (k, first or way))
            store = "fz_walk%d(&mut h%d, %s);" % (k, k, ref)
        else:
            store = "let l: *mut FzL = &mut h%d; let v: *u8 = %s; %s" % (k, ref, way)
        if escape:
            lines = [outer, "if true {"] + ["    " + l for l in body + [head, store] + end] + ["}", "let _ = fz_smash();", read]
        else:
            lines = ["if true {"] + ["    " + l for l in body + [outer, head, store, "let _ = fz_smash();", read] + end] + ["}"]
        return Action(lines, funcs=funcs, escape=escape, run=None if escape else lambda st, out: out.append(shown))

    def nested_holder(self):
        """Same scope, but the helper stores through a pointer it reads from memory (n.b.v):
        safe, and rejected by design (docs/checkers.html, conservative)."""
        k = self.fresh()
        v, shown = self.value("b")
        lines = ["let x%d: u8 = %d;" % (k, v), "let mut bn%d: FzB = FzB { v: &g0 };" % k,
                 "let mut n%d: FzN = FzN { b: &mut bn%d };" % (k, k), "fz_put_nested(&mut n%d, &x%d);" % (k, k)]
        return Action(lines, nested=True)

    def read(self):
        tgt = self.rng.choice(TARGETS)

        def run(st, out):
            out.append(st[tgt])
        return Action(["let _ = fz_smash();", read_line(tgt)], run=run)

    def reuse(self, line):
        """line, a function or statements, after a block that uses one of its names for something else."""
        names = re.findall(r"let (?:mut )?([a-z]+)\b", line)
        if not names or self.rng.random() < 0.7:
            return ""
        first = self.rng.choice(["1 + 2", "3 > 2", "7", "\"x\"", "-2", "!true"])
        return "if true { let %s = %s; let _ = %s; } " % ((n := self.rng.choice(names)), first, n)

    def program(self):
        acts = []
        unsafe = self.rng.random() < 0.5
        for _ in range(self.rng.randrange(2, 7)):
            r = self.rng.random()
            if r < 0.2:
                acts.append(self.same_scope())
            elif r < 0.35:
                acts.append(self.rng.choice([self.loop_same_scope, self.loop_inner_holder])())
            elif r < 0.45:
                acts.append(self.producer(escape=False))
            elif r < 0.6:
                acts.append(self.rng.choice([self.address, self.walk])(escape=False))
            elif r < 0.75:
                acts.append(self.inner_holder())
            else:
                acts.append(self.read())
            if self.rng.random() < 0.3:
                acts.append(self.read())
        if unsafe:
            maker = self.rng.choice([self.escape_block, self.escape_loop, lambda: self.producer(escape=True),
                                     lambda: self.address(escape=True), lambda: self.walk(escape=True)])
            acts.insert(self.rng.randrange(len(acts) + 1), maker())
        if self.rng.random() < 0.05:
            acts.insert(self.rng.randrange(len(acts) + 1), self.nested_holder())
        acts.append(self.read())
        return acts


def label(acts):
    """(SAFE or ESCAPE, expected stdout lines, has a nested-holder action)."""
    if any(a.escape for a in acts):
        return ESCAPE, None, any(a.nested for a in acts)
    st = {"b": "1", "t": "1", "s": "ok"}
    out = []
    for a in acts:
        a.run(st, out)
    out.append("true")  # the last line of main reads every target
    return SAFE, out, any(a.nested for a in acts)


def render(acts):
    used = set()
    funcs = []
    for a in acts:
        for l in a.lines:
            used.update(helpers_of(l))
        for f in a.funcs:
            used.update(helpers_of(f))
            funcs.append(f)
    out = ["struct FzB { v: *u8 }", "struct FzS { s: string }", "struct FzN { b: *mut FzB }",
           "struct FzC { x: u8, a: [2]u8 }", "struct FzH { c: *mut FzC }", "struct FzR<T> { r: *T }",
           "struct FzL { v: *u8, next: *mut FzL }", ""]
    if any("arena_" in l for a in acts for l in a.lines):
        out.insert(0, 'import "std/mem.oc";')
    for name in HELPERS:
        if name in used:
            out += [HELPERS[name], ""]
    for f in funcs:
        out += [f, ""]
    out += ["fn main() {", "    let g0: u8 = 1;", "    let g1: u8 = 2;",
            "    let mut b: FzB = FzB { v: &g0 };", "    let mut t: *u8 = &g0;",
            "    let mut s: FzS = FzS { s: \"ok\" };"]
    for a in acts:
        out += ["    " + l for l in a.lines]
    out.append("    print(g1 > 0 && *t > 0 && *b.v > 0 && s.s.len > 0);")
    out.append("}")
    return "\n".join(out) + "\n"


def generate(seed):
    return Gen(random.Random(seed)).program()
