"""Slices of an array that may be changed and of one that may not, in variables, structs, arrays and
behind pointers, copied and replaced in branches and loops, and one write through one of them. An
interpreter follows every state that the program can be in, and says whether that write can reach the
array that may not be changed. The checker used to forget it after s = s[1..], after a copy of a
pointer, and when a pointer could point to one of two variables; and it did not end when a loop
stored both an address and the result of a call in the same pointer (#270); nor did it know where a
pointer leads that a function returns (#278)."""

import random

SAFE, WRONG = "safe", "wrong"

HEAD = """struct W { s: []i64, n: i64 }
struct H { p: *mut W, k: i64 }
struct K { q: *mut i64, k: i64 }
fn cond() -> bool { return true; } // stands for any condition: no checker looks into it
fn same_s(s: []i64) -> []i64 { return s; }
fn same_p(p: *mut W) -> *mut W { return p; }
fn pick(a: *mut W, b: *mut W) -> *mut W { if cond() { return a; } return b; }
fn slice_of(w: W) -> []i64 { return w.s; }
fn make(s: []i64) -> W { return W { s: s, n: 1 }; }
fn put(p: *mut W, s: []i64) { p.s = s; }
fn at(s: []i64) -> *mut i64 { return &mut s[0]; }
fn at_in(w: W) -> *mut i64 { return at(w.s); }
fn hold(s: []i64) -> K { return K { q: at(s), k: 0 }; }
fn poke(s: []i64) { s[0] = 1; }
fn poke_num(q: *mut i64) { *q = 1; }
fn poke_in(w: W) { w.s[0] = 1; }
fn poke_at(p: *mut W) { p.s[0] = 1; }
fn main() {
    let fixed: [3]i64 = [1, 2, 3];
    let mut open: [3]i64 = [1, 2, 3];
"""


class Skip(Exception):
    """Too many states."""


# A state maps each variable to its value: s1 to the name of an array, w1 (and a1.0, a1.1) to that of
# its slice, q1 and k1 (pointers to a number) too, p1 and h1 to the name of a struct, v1 to that of an array of structs. An expression is
# (text, f), and f(state) lists the values that it can have; a place is (text, g), and g(state) the
# variables that it can be.

def const(name):
    return lambda st: [name]


def var(name):
    return lambda st: [st[name]]


class Gen:
    def __init__(self, rng):
        self.rng, self.n = rng, 0

    def structs(self, env, deep):
        """Places that hold a W. A pointer may only be given one declared as far out as itself."""
        out = [(v, const(v)) for v, d in env if v[0] == "w" and d <= deep]
        out += [("%s[%d]" % (v, i), const("%s.%d" % (v, i))) for v, d in env if v[0] == "a" and d <= deep for i in (0, 1)]
        return out

    def behind(self, env):
        out = [(v, var(v)) for v, _ in env if v[0] == "p"]
        out += [(v + ".p", var(v)) for v, _ in env if v[0] == "h"]
        out += [("%s[%d]" % (v, i), lambda st, v=v, i=i: ["%s.%d" % (st[v], i)]) for v, _ in env if v[0] == "v" for i in (0, 1)]
        return out

    def slices(self, env):
        """Places that hold a slice."""
        return ([(v, const(v)) for v, _ in env if v[0] == "s"]
                + [(t + ".s", g) for t, g in self.structs(env, 99) + self.behind(env)])

    def slice(self, env):
        way, places = self.rng.random(), self.slices(env)
        if way < 0.15:
            return "fixed[..]", const("fixed")
        if way < 0.45 or not places:
            return "open[..]", const("open")
        text, g = self.rng.choice(places)
        read = lambda st: [st[x] for x in g(st)]
        if text.endswith(".s") and way < 0.55 and text[0] in "wa":
            return "slice_of(%s)" % text[:-2], read
        return (text + "[1..]" if way < 0.65 else "same_s(%s)" % text if way < 0.75 else text), read

    def struct(self, env):
        way, places = self.rng.random(), self.structs(env, 99) + [("*" + t, g) for t, g in self.behind(env) if t[0] == "p"]
        if way < 0.4 or not places:
            t, f = self.slice(env)
            return ("make(%s)" % t if way < 0.15 else "W { s: %s, n: 0 }" % t), f
        text, g = self.rng.choice(places)
        return text, lambda st: [st[x] for x in g(st)]

    def pointer(self, env, deep):
        ways = [("&mut " + t, g) for t, g in self.structs(env, deep)]
        ways += [(v + (".p" if v[0] == "h" else ""), var(v)) for v, d in env if v[0] in "ph" and d <= deep]
        if not ways:
            return None
        (a, f), (b, g), way = self.rng.choice(ways), self.rng.choice(ways), self.rng.random()
        if way < 0.2:
            return "pick(%s, %s)" % (a, b), lambda st: f(st) + g(st)
        return ("same_p(%s)" % a if way < 0.4 else a), f

    def number(self, env, held):
        """A pointer to the first number of an array; with `held`, in a K."""
        old = [(v, d) for v, d in env if v[0] in "qk"]
        if old and self.rng.random() < 0.3:
            v = self.rng.choice(old)[0]
            t, f = v + (".q" if v[0] == "k" else ""), var(v)
            return "K { q: %s, k: 0 }" % t if held else t, f
        t, f = self.slice(env)
        if held and self.rng.random() < 0.5:
            return "hold(%s)" % t, f
        t = "at_in(%s)" % t[9:-1] if t.startswith("slice_of(") else "at(%s)" % t
        return "K { q: %s, k: 0 }" % t if held else t, f

    def view(self, env, deep):
        ways = [(v + "[..]", const(v)) for v, d in env if v[0] == "a" and d <= deep]
        ways += [(v, var(v)) for v, d in env if v[0] == "v" and d <= deep]
        return self.rng.choice(ways) if ways else None

    def let(self, env, deep):
        """(text, [(variable, values)], variable)"""
        self.n += 1
        kind = self.rng.choice("ssswwppphavqk")
        v = "%s%d" % (kind, self.n)
        if kind == "a":
            (t, f), (u, g) = self.struct(env), self.struct(env)
            return "let mut %s: [2]W = [%s, %s];" % (v, t, u), [(v + ".0", f), (v + ".1", g)], v
        e = self.number(env, kind == "k") if kind in "qk" else {"s": self.slice, "w": self.struct}[kind](env) if kind in "sw" else (self.view if kind == "v" else self.pointer)(env, deep)
        if not e:
            return None
        t, f = e
        types = {"s": "[]i64", "w": "W", "p": "*mut W", "h": "H", "v": "[]W", "q": "*mut i64", "k": "K"}
        return "let mut %s: %s = %s;" % (v, types[kind], "H { p: %s, k: 0 }" % t if kind == "h" else t), [(v, f)], v

    def set(self, env):
        """(text, places, values)"""
        rng, way = self.rng, self.rng.random()
        if way < 0.45:
            t, g = rng.choice(self.slices(env) or [(None, None)])
            if not t:
                return None
            u, f = self.slice(env)
            if t[0] == "p" and rng.random() < 0.3:
                return "put(%s, %s);" % (t[:-2], u), g, f
            return "%s = %s;" % (t, u), g, f
        if way < 0.65:
            places = self.structs(env, 99) + [("*" + t, g) for t, g in self.behind(env) if t[0] == "p"]
            if not places:
                return None
            (t, g), (u, f) = rng.choice(places), self.struct(env)
            return "%s = %s;" % (t, u), g, f
        vs = [(v, d) for v, d in env if v[0] in "phvqk"]
        if not vs:
            return None
        v, d = rng.choice(vs)
        if v[0] in "qk":
            t, f = self.number(env, v[0] == "k")
            return "%s = %s;" % (v, t), const(v), f
        e = self.view(env, d) if v[0] == "v" else self.pointer(env, d)
        return e and ("%s = %s;" % (v + ".p" if v[0] == "h" else v, e[0]), const(v), e[1])

    def write(self, env):
        way, places = self.rng.random(), self.slices(env)
        if not places:
            return None
        t, g = self.rng.choice(places)
        read = lambda st: [st[x] for x in g(st)]
        numbers = [v for v, _ in env if v[0] in "qk"]
        if self.rng.random() < 0.25:
            u, f = (lambda v: (v + (".q" if v[0] == "k" else ""), var(v)))(self.rng.choice(numbers)) if numbers else ("at(%s)" % t, read)
            return self.rng.choice(("*%s = 1;", "poke_num(%s);")) % u, f
        if way < 0.6 or not t.endswith(".s"):
            return ("%s[0] = 1;" % t if way < 0.45 else "poke(%s);" % t), read
        if t[0] in "pv" or t.endswith(".p.s"):
            return ("poke_at(%s);" % t[:-2] if t[0] in "ph" else "poke(%s);" % t), read
        return "poke_in(%s);" % t[:-2], read

    def block(self, env, depth):
        rng, out, env = self.rng, [], list(env)
        for _ in range(rng.randint(2, 6)):
            way = rng.random()
            if way < 0.45 or not env:
                s = self.let(env, depth)
                if s:
                    out.append(("let", s[0], s[1]))
                    env.append((s[2], depth))
            elif way < 0.8:
                s = self.set(env)
                if s:
                    out.append(("set",) + s)
            elif depth < 3:
                kind = rng.choice(("if", "if", "loop"))
                other = self.block(env, depth + 1) if kind == "if" and rng.random() < 0.4 else []
                out.append((kind, self.block(env, depth + 1), other))
            if rng.random() < 0.5:
                s = self.write(env)
                if s:
                    out.append(("write",) + s)
        return out


def writes(block):
    for s in block:
        if s[0] == "write":
            yield s
        elif s[0] in ("if", "loop"):
            yield from writes(s[1])
            yield from writes(s[2])


def render(block, chosen, ids, ind="    "):
    out = []
    for s in block:
        if s[0] in ("let", "set") or s is chosen:
            out.append(ind + s[1])
        elif s[0] == "loop":
            ids.append(1)
            out += ["%sfor i%d in 0..5000 {" % (ind, len(ids))] + render(s[1], chosen, ids, ind + "    ") + [ind + "}"]
        elif s[0] == "if":
            out += [ind + "if cond() {"] + render(s[1], chosen, ids, ind + "    ")
            out += ([ind + "} else {"] + render(s[2], chosen, ids, ind + "    ") if s[2] else []) + [ind + "}"]
    return out


def run(block, states, chosen):
    """(the states after the block, whether the chosen write reached the array that may not be changed)"""
    wrong, before = False, {k for st in states for k, _ in st}
    for s in block:
        if len(states) > 3000:
            raise Skip
        if s[0] == "if":
            (a, x), (b, y) = run(s[1], states, chosen), run(s[2], states, chosen)
            states, wrong = a | b, wrong or x or y
        elif s[0] == "loop":
            new = states
            while new:
                after, x = run(s[1], new, chosen)
                new, wrong = after - states, wrong or x
                states = states | new
        elif s[0] == "write":
            wrong = wrong or s is chosen and any("fixed" in s[2](dict(st)) for st in states)
        else:
            out = set()
            for st in states:
                st = dict(st)
                sets = [[(v, x) for x in f(st)] for v, f in s[2]] if s[0] == "let" else [[(v, x) for v in s[2](st) for x in s[3](st)]]
                news = [st]
                for choices in sets:
                    news = [dict(n, **{v: x}) for n in news for v, x in choices]
                out |= {frozenset(n.items()) for n in news}
            states = out
    return {frozenset(kv for kv in st if kv[0] in before) for st in states}, wrong


def generate(seed):
    """(source, label)"""
    rng = random.Random(seed)
    while True:
        block = Gen(rng).block([], 0)
        all_writes = list(writes(block))
        if not all_writes:
            continue
        chosen = rng.choice(all_writes)
        try:
            label = WRONG if run(block, {frozenset()}, chosen)[1] else SAFE
        except Skip:
            continue
        if label == SAFE and rng.random() < 0.7:
            continue                                           # most random ones are right
        return HEAD + "\n".join(render(block, chosen, [])) + "\n}\n", label
