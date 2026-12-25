"""Random programs in which called functions store memory of an arena, with their ground truth.

A function gets registers and nodes of its caller and another arena, makes an arena of its own and frees
it at the end. In between it allocates from both, links nodes, and keeps pointers in variables, structs and
tables, most of the time through helpers. The model runs the statements on objects.

Ground truth, from the model (docs/checkers.html, arena lifetimes):
  ESCAPE  at the end, something that the caller can reach is memory of the freed arena;
  SAFE    nothing is. If something was in between, or memory of the other arena leads to it, the checker
          may reject the program all the same.
The checker does not tell the elements of an arena's memory apart. Once a pointer into the arena was
stored there, one that is read there may be it -> false-positive-own-arena (conservative).
"""

import random

SAFE, ESCAPE, INVALID = "safe", "escape", "invalid"

PRELUDE = '''import "std/mem.oc";
import "std/str.oc";
struct FzN { v: i64, next: *mut FzN }
struct FzR { first: *mut FzN, name: string, deep: *mut FzR }
struct FzB { n: *mut FzN, r: *mut FzR, s: string }

fn fz_id(n: *mut FzN) -> *mut FzN { return n; }
fn fz_next(n: *mut FzN) -> *mut FzN { return n.next; }
fn fz_deep(r: *mut FzR) -> *mut FzR { return r.deep; }
fn fz_first(r: *mut FzR) -> *mut FzN { return r.first; }
fn fz_make(a: *mut Arena, v: i64) -> *mut FzN { let n: *mut FzN = arena_new<FzN>(a); n.v = v; return n; }
fn fz_pair(a: *mut Arena, v: i64) -> *mut FzN { let n: *mut FzN = fz_make(a, v); fz_link(n, fz_make(a, v + 1)); return n; }
fn fz_link(x: *mut FzN, y: *mut FzN) { x.next = y; }
fn fz_set(o: *mut *mut FzN, n: *mut FzN) { *o = n; }
fn fz_skip(p: *mut *mut FzN) { *p = (*p).next; }
fn fz_down(p: *mut *mut FzR) { *p = (*p).deep; }
fn fz_step(b: *mut FzB) { b.n = b.n.next; }
fn fz_fill(t: []*mut FzN, i: usize, n: *mut FzN) { t[i] = n; }
fn fz_put1(r: *mut FzR, n: *mut FzN) { r.first = n; }
fn fz_put2(r: *mut FzR, n: *mut FzN) { r.deep.first = n; }
fn fz_putn(r: *mut FzR, n: *mut FzN) { r.first = n.next; }
fn fz_putc(r: *mut FzR, n: *mut FzN) { fz_put1(r.deep, n); }
fn fz_putb(r: *mut FzR, b: *FzB) { r.first = b.n; }
fn fz_putv(b: FzB) { b.r.first = b.n; }
fn fz_putt(r: *mut FzR, t: []*mut FzN, i: usize) { r.first = t[i]; }
fn fz_mk1(r: *mut FzR, a: *mut Arena, v: i64) { r.first = fz_make(a, v); }
fn fz_mk2(r: *mut FzR, a: *mut Arena, v: i64) { r.deep.first = fz_make(a, v); }
fn fz_name1(r: *mut FzR, s: string) { r.name = s; }
fn fz_name2(r: *mut FzR, s: string) { r.deep.name = s; }
fn fz_nameb(r: *mut FzR, b: *FzB) { r.name = b.s; }
fn fz_namev(r: *mut FzR, b: FzB) { r.name = b.s; }
fn fz_namet(r: *mut FzR, t: []string, i: usize) { r.name = t[i]; }
fn fz_hook(r: *mut FzR, q: *mut FzR) { r.deep = q; }
'''

MAIN = '''fn main() {
    let null: *mut FzN = (0).as(*mut FzN);
    let mut o: Arena = arena_init(65536);
    let n3: *mut FzN = fz_make(&mut o, 3);
    let n2: *mut FzN = fz_make(&mut o, 2);
    let n1: *mut FzN = fz_make(&mut o, 1);
    n1.next = n2;
    n2.next = n3;
    let r3: *mut FzR = arena_new<FzR>(&mut o);
    let r2: *mut FzR = arena_new<FzR>(&mut o);
    let r1: *mut FzR = arena_new<FzR>(&mut o);
    *r3 = FzR { first: n3, name: "three", deep: (0).as(*mut FzR) };
    *r2 = FzR { first: n2, name: "two", deep: r3 };
    *r1 = FzR { first: n1, name: "one", deep: r2 };
    fz_run(r1, n1, &mut o);
    let mut r: *mut FzR = r1;
    let mut i: i32 = 0;
    while r != (0).as(*mut FzR) && i < 4 {
        print(r.name);
        let mut n: *mut FzN = r.first;
        let mut k: i32 = 0;
        while n != null && k < 4 { print(n.v); n = n.next; k = k + 1; }
        r = r.deep;
        i = i + 1;
    }
    arena_deinit(&mut o);
}
'''


FIELDS = ("next", "first", "deep", "name", "n", "r", "s")


class Obj:
    def __init__(self, own, **fields):
        self.own = own
        self.__dict__.update(fields)


class Bad(Exception):
    """The statement needs a variable or an object that is not there."""


class Model:
    """Runs the actions; env holds the function's variables. Strings are (text, own)."""

    def __init__(self):
        n3 = Obj(False, v=3, next=None)
        n2 = Obj(False, v=2, next=n3)
        n1 = Obj(False, v=1, next=n2)
        r3 = Obj(False, first=n3, name=("three", False), deep=None)
        r2 = Obj(False, first=n2, name=("two", False), deep=r3)
        self.root = Obj(False, first=n1, name=("one", False), deep=r2)
        self.env = {"r": self.root, "src": n1, "t": [n1] * 3, "ts": [("t", False)] * 2}
        self.caller = [n1, n2, n3, self.root, r2, r3]
        self.other = []             # what is taken from the other arena
        self.kept = []              # the objects and tables in the function's arena, and its structs
        self.out, self.was_out, self.mixed = [], False, False

    def get(self, e):
        k = e[0]
        if k == "var":
            if e[1] not in self.env:
                raise Bad
            return self.env[e[1]]
        if k == "new":
            return self.made(Obj(e[1] == "&mut a", v=e[2], next=None))
        if k == "pair":
            own = e[1] == "&mut a"
            self.mixed = self.mixed or own
            return self.made(Obj(own, v=e[2], next=self.made(Obj(own, v=e[2] + 1, next=None))))
        if k == "reg":
            return self.made(Obj(True, first=self.get(e[1]), name=("own", False), deep=self.get(e[2])))
        if k == "tab":
            return self.env["t"][e[1]]
        if k == "stab":
            return self.env["ts"][e[1]]
        if k == "id":
            return self.get(e[1])
        if k in FIELDS:
            x = getattr(self.need(e[1]), k, Bad)
            if x is Bad:
                raise Bad
            return x
        if k == "text":
            return (e[1], False)
        if k == "cat":
            return (self.get(e[2])[0] + e[3], e[1] == "&mut a")
        if k == "cut":
            s, own = self.get(e[1])
            return (s[1:], own)
        raise Bad

    def made(self, x):
        (self.kept if x.own else self.other).append(x)
        return x

    def need(self, e):
        x = self.get(e)
        if x is None:
            raise Bad
        return x

    def run(self, act):
        k = act[0]
        if k in ("let", "set"):
            if (k == "set") != (act[1] in self.env):
                raise Bad
            old, new = self.env.get(act[1]), self.get(act[2])
            if k == "set" and act[3] is not False:  # through a pointer: the checker keeps the old value as well
                self.mixed = self.mixed or any(x is not None and x.own for x in (old, new))
            self.env[act[1]] = new
        elif k == "box":
            self.env[act[1]] = self.made(Obj(True, n=self.get(act[2]), r=self.need(act[3]), s=self.get(act[4])))
        elif k == "field":
            setattr(self.need(act[1]), act[2], self.get(act[3]))
        elif k == "fill":
            self.env["t"] = self.env["t"][:]
            self.env["t"][act[1]] = self.get(act[2])
        elif k == "sfill":
            self.env["ts"] = self.env["ts"][:]
            self.env["ts"][act[1]] = self.get(act[2])
        elif k == "show":
            self.out.append(str(self.need(act[1]).v))
        self.was_out = self.was_out or self.escaped(self.caller + self.other)
        held = [getattr(x, f) for x in self.kept for f in FIELDS if hasattr(x, f)] + self.env["t"] + self.env["ts"]
        # A string in a struct is not followed: if the function has one of its own, it may be that.
        if any(isinstance(x, tuple) and x[1] for x in self.env.values()):
            self.mixed = self.mixed or any(v[0] == "b" for v in self.env)
        self.mixed = self.mixed or any(x[1] if isinstance(x, tuple) else x is not None and x.own for x in held)

    def escaped(self, start):
        todo, seen = list(start), set()
        while todo:
            x = todo.pop()
            if x is None or id(x) in seen:
                continue
            seen.add(id(x))
            if x.own or (hasattr(x, "name") and x.name[1]):
                return True
            todo += [getattr(x, f) for f in ("next", "first", "deep") if hasattr(x, f)]
        return False

    def walk(self):
        """What main prints after the call."""
        out, r, i = [], self.root, 0
        while r is not None and i < 4:
            out.append(r.name[0])
            n, k = r.first, 0
            while n is not None and k < 4:
                out.append(str(n.v))
                n, k = n.next, k + 1
            r, i = r.deep, i + 1
        return out


def text(e):
    k = e[0]
    if k == "var":
        return e[1]
    if k == "new":
        return "fz_make(%s, %d)" % (e[1], e[2])
    if k == "pair":
        return "fz_pair(%s, %d)" % (e[1], e[2])
    if k == "tab":
        return "t[%d]" % e[1]
    if k == "stab":
        return "ts[%d]" % e[1]
    if k == "id":
        return "fz_id(%s)" % text(e[1])
    if k in ("next", "first", "deep") and (e[2] or e[1][0] != "var"):
        return "fz_%s(%s)" % (k, text(e[1]))
    if k in FIELDS:
        return "%s.%s" % (text(e[1]), k)
    if k == "text":
        return '"%s"' % e[1]
    if k == "cat":
        return 'str_concat(%s, %s, "%s")' % (e[1], text(e[2]), e[3])
    if k == "cut":
        return "%s[1..]" % text(e[1])
    raise ValueError(e)


TYPES = {"n": "*mut FzN", "r": "*mut FzR", "s": "string"}


def line(act):
    k = act[0]
    if k == "let":
        if act[2][0] == "reg":
            return "let mut %s: *mut FzR = arena_new<FzR>(&mut a); *%s = FzR { first: %s, name: \"own\", deep: %s };" % (
                act[1], act[1], text(act[2][1]), text(act[2][2]))
        return "let mut %s: %s = %s;" % (act[1], TYPES[act[3]], text(act[2]))
    if k == "set":
        if isinstance(act[3], str):
            return "%s(&mut %s);" % (act[3], act[1])
        return ("fz_set(&mut %s, %s);" if act[3] else "%s = %s;") % (act[1], text(act[2]))
    if k == "box":
        return "let mut %s: FzB = FzB { n: %s, r: %s, s: %s };" % (act[1], text(act[2]), text(act[3]), text(act[4]))
    if k == "field":
        return act[4]
    if k == "fill":
        return ("fz_fill(t, %d, %s);" if act[3] else "t[%d] = %s;") % (act[1], text(act[2]))
    if k == "sfill":
        return "ts[%d] = %s;" % (act[1], text(act[2]))
    return "print(%s.v);" % text(act[1])


class Gen:
    def __init__(self, rng):
        self.rng, self.k, self.acts, self.model = rng, 0, [], Model()

    def name(self, kind):
        self.k += 1
        return "%s%d" % (kind, self.k)

    def names(self, kind):
        return [v for v in self.model.env if v[0] == kind and v[1:].isdigit()]

    def arena(self):
        return self.rng.choice(["&mut a", "&mut a", "o"])

    def node(self, depth=2):
        rng, k = self.rng, self.rng.randrange(12)
        if k < 2 and self.names("q"):
            return ("var", rng.choice(self.names("q")))
        if k < 4:
            return ("new", self.arena(), rng.randrange(10, 99))
        if k == 4:
            return ("pair", self.arena(), rng.randrange(10, 99))
        if k == 5:
            return ("tab", rng.randrange(3))
        if k == 6 and self.names("b"):
            return ("n", ("var", rng.choice(self.names("b"))), False)
        if k == 7 and depth:
            return ("id", self.node(depth - 1))
        if k in (8, 9) and depth:
            return ("next", self.node(depth - 1), rng.random() < 0.5)
        if k == 10:
            return ("first", self.reg(1), rng.random() < 0.5)
        return ("var", "src")

    def reg(self, depth=2):
        k = self.rng.randrange(8)
        if k < 2 and depth:
            return ("deep", self.reg(depth - 1), self.rng.random() < 0.5)
        if k < 4 and self.names("g"):
            return ("var", self.rng.choice(self.names("g")))
        if k == 4 and self.names("b"):
            return ("r", ("var", self.rng.choice(self.names("b"))), False)
        return ("var", "r")

    def string(self, depth=2):
        rng, k = self.rng, self.rng.randrange(8)
        if k < 2 and depth:
            return ("cat", self.arena(), self.string(depth - 1), rng.choice(["x", "yz"]))
        if k == 2 and self.names("s"):
            return ("var", rng.choice(self.names("s")))
        if k == 3:
            return ("stab", rng.randrange(2))
        if k == 4:
            return ("name", ("var", "r"), False)
        if k == 6 and self.names("b"):
            return ("s", ("var", rng.choice(self.names("b"))), False)
        if k == 5 and depth:
            return ("cut", ("cat", self.arena(), ("text", "ab"), "c"))
        return ("text", rng.choice(["k", "lm"]))

    def action(self):
        rng, k = self.rng, self.rng.randrange(20)
        n, r = self.node(), self.reg()
        N, R = text(n), text(r)
        if k < 4:
            return ("let", self.name("q"), n, "n")
        if k == 4 and rng.random() < 0.4:
            x, field, how = rng.choice([("q", "next", "fz_skip"), ("g", "deep", "fz_down"), ("b", "n", "fz_step")])
            if self.names(x):
                x = ("var", rng.choice(self.names(x)))
                if how == "fz_step":
                    return ("field", x, "n", ("next", ("n", x, False), False), "fz_step(&mut %s);" % x[1])
                return ("set", x[1], (field, x, False), how)
        if k == 4 and self.names("q"):
            return ("set", rng.choice(self.names("q")), n, rng.random() < 0.6)
        if k == 5:
            return ("let", self.name("g"), r, "r")
        if k == 6:
            return ("let", self.name("g"), ("reg", n, r), "r")
        if k == 7:
            return ("box", self.name("b"), n, r, self.string())
        if k in (8, 9):
            return ("fill", rng.randrange(3), n, rng.random() < 0.5)
        if k == 10:
            return rng.choice([("sfill", rng.randrange(2), self.string()), ("let", self.name("s"), self.string(), "s")])
        if k in (11, 12):
            x = self.node(1)
            return ("field", x, "next", n, "fz_link(%s, %s);" % (text(x), N))
        if k == 13:
            return ("show", ("var", rng.choice(self.names("q") + ["src"])))
        if k == 14:
            s, i = self.string(), rng.randrange(2)
            if rng.random() < 0.2:
                return ("field", r, "name", ("stab", i), "fz_namet(%s, ts, %d);" % (R, i))
            if self.names("b") and rng.random() < 0.5:
                b = rng.choice(self.names("b"))
                if rng.random() < 0.3:
                    return ("field", ("var", b), "s", s, "%s.s = %s;" % (b, text(s)))
                return ("field", r, "name", ("s", ("var", b), False), rng.choice(["fz_nameb(%s, &%s);", "fz_namev(%s, %s);"]) % (R, b))
            if rng.random() < 0.5:
                return ("field", r, "name", s, "fz_name1(%s, %s);" % (R, text(s)))
            return ("field", ("deep", r, False), "name", s, "fz_name2(%s, %s);" % (R, text(s)))
        if k == 15 and self.names("g"):
            g = ("var", rng.choice(self.names("g")))
            return ("field", g, "deep", r, "fz_hook(%s, %s);" % (text(g), R))
        deep = ("deep", r, False)
        b = rng.choice(self.names("b")) if self.names("b") else None
        i = rng.randrange(3)
        if r[0] == "var" and rng.random() < 0.3:
            s = self.string()
            return rng.choice([("field", r, "first", n, "%s.first = %s;" % (R, N)), ("field", deep, "first", n, "%s.deep.first = %s;" % (R, N)),
                               ("field", r, "name", s, "%s.name = %s;" % (R, text(s))), ("field", ("var", "src"), "next", n, "src.next = %s;" % N)])
        ways = [("field", r, "first", n, "fz_put1(%s, %s);" % (R, N)), ("field", deep, "first", n, "fz_put2(%s, %s);" % (R, N)),
                ("field", deep, "first", n, "fz_putc(%s, %s);" % (R, N)), ("field", r, "first", ("next", n, False), "fz_putn(%s, %s);" % (R, N)),
                ("field", r, "first", ("tab", i), "fz_putt(%s, t, %d);" % (R, i))]
        if b:
            ways += [("field", r, "first", ("n", ("var", b), False), "fz_putb(%s, &%s);" % (R, b)),
                     ("field", ("r", ("var", b), False), "first", ("n", ("var", b), False), "fz_putv(%s);" % b)]
        v, a = rng.randrange(10, 99), self.arena()
        ways += [("field", r, "first", ("new", a, v), "fz_mk1(%s, %s, %d);" % (R, a, v)), ("field", deep, "first", ("new", a, v), "fz_mk2(%s, %s, %d);" % (R, a, v))]
        return rng.choice(ways)

    def program(self, tries=400):
        want, calm = self.rng.randrange(2, 9), self.rng.random() < 0.6
        while len(self.acts) < want and tries:
            tries -= 1
            act = self.action()
            m = replay(self.acts + [act])
            if m is None or (calm and m.was_out):
                continue
            self.acts.append(act)
            self.model = m
        return self.acts


def replay(acts):
    m = Model()
    try:
        for a in acts:
            m.run(a)
    except (Bad, AttributeError):
        return None
    return m


def label(acts):
    """(SAFE, ESCAPE or INVALID, whether something was out in between, whether the arena's memory held
    pointers into the arena, what the program prints)."""
    m = replay(acts)
    if m is None:
        return INVALID, False, False, []
    return (ESCAPE if m.escaped(m.caller) else SAFE), m.was_out, m.mixed, m.out + m.walk()


def render(acts):
    out = [PRELUDE, "fn fz_run(r: *mut FzR, src: *mut FzN, o: *mut Arena) {", "    let mut a: Arena = arena_init(65536);",
           "    let t: []*mut FzN = arena_slice<*mut FzN>(&mut a, 3);", "    t[0] = src; t[1] = src; t[2] = src;",
           "    let ts: []string = arena_slice<string>(&mut a, 2);", '    ts[0] = "t"; ts[1] = "t";']
    out += ["    " + line(a) for a in acts]
    return "\n".join(out + ["    arena_deinit(&mut a);", "}", "", MAIN])


def generate(seed):
    return Gen(random.Random(seed)).program()
