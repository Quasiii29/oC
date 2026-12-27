"""Random programs for control flow, with an interpreter that predicts their output.

Functions with nested if, while, for, match, break, continue, return, try, catch and defer, names
declared again in inner blocks, generic functions, errors passed on and panics. The rules
(docs/syntax.html): a defer runs when its block is left in any way but a panic, the last one first,
with the variables visible where it is written; a value returned is computed before that; the
bounds of a for are computed once; for x in a reads each element when its turn comes.

A statement is a list [kind, ...] whose blocks are lists of statements, an expression a tuple.
"""

import random

MOD = 1009
NAMES = ["a", "b", "c", "d", "e"]

PRELUDE = '''enum K { Red, Green, Blue }
enum E { Low, Mid, High }
struct P { x: i32, y: i32 }

fn fz_kind(n: i32) -> K {
    if n % 3 == 0 { return K.Red; }
    if n % 3 == 1 { return K.Green; }
    return K.Blue;
}

fn fz_tick(p: *mut i32) -> i32 {
    *p = *p + 1;
    return *p;
}

fn fz_say(n: i32) -> i32 {
    print(n);
    return n;
}

fn fz_check(n: i32) -> i32!E {
    if n % 4 == 1 { return Err(E.Mid); }
    if n % 7 == 3 { return Err(E.High); }
    return Ok(n);
}

'''
KINDS, ERRORS = ["Red", "Green", "Blue"], ["Low", "Mid", "High"]
GENERIC = {"i32": ("%d", lambda n: n), "i64": ("%d", lambda n: n), "string": ('"s%d"', lambda n: "s%d" % n),
           "bool": ("(%d > 4)", lambda n: "true" if n > 4 else "false")}


class Fn:
    """ret: int, err (i32!E), void, gen (T) or generr (T!E); params n: i32, p: *mut i32 (and g: T)."""

    def __init__(self, name, ret, body):
        self.name, self.ret, self.body = name, ret, body


# ---------------------------------------------------------------------------------------
# generator

class Gen:
    def __init__(self, rng):
        self.r, self.fns, self.unique = rng, [], 0

    def fresh(self, prefix):
        self.unique += 1
        return "%s%d" % (prefix, self.unique)

    def pick(self, scopes, mutable):
        seen, out = set(), []
        for s in reversed(scopes):
            for n, m in s.items():
                if n not in seen:
                    seen.add(n)
                    if m or not mutable:
                        out.append(n)
        return self.r.choice(sorted(out)) if out else None

    def call(self, scopes, rets, d):
        fs = [f for f in self.fns if f.ret in rets]
        if not fs:
            return None
        f = self.r.choice(fs)
        return ("call", f.name, self.expr(scopes, d - 1, False), self.r.choice(sorted(GENERIC)) if f.ret.startswith("gen") else None, self.r.randrange(9))

    def expr(self, scopes, d, may_try):
        c = self.r.randrange(14) if d > 0 else self.r.randrange(4)
        if c <= 1:
            return ("lit", self.r.randrange(10))
        if c <= 3:
            n = self.pick(scopes, False)
            return ("var", n) if n else ("lit", 3)
        if c <= 6:
            return ("bin", self.r.choice("+*-"), self.expr(scopes, d - 1, may_try), self.expr(scopes, d - 1, may_try))
        if c == 7:
            return ("say", self.expr(scopes, d - 1, may_try))
        if c == 8:
            return ("tick",)
        if c == 9:
            return ("check", self.r.choice(["try", "catch"]) if may_try == 2 else "catch", self.expr(scopes, d - 1, may_try), self.expr(scopes, 0, False)) if may_try else ("tick",)
        if c == 10:
            return ("elem", self.expr(scopes, d - 1, may_try))
        if c == 11:
            return ("field", self.r.choice("xy"))
        if c == 12:
            # never by a literal: 2 / (0 % 6) next to a try panics after it, not before (known)
            return ("div", self.expr(scopes, d - 1, may_try), ("var", self.pick(scopes, False) or "n"))
        return self.call(scopes, ["int"], d) or ("lit", 7)

    def cond(self, scopes, d, may_try):
        c = self.r.randrange(8)
        if c == 0 and d > 0:
            return ("and", self.cond(scopes, d - 1, may_try), self.cond(scopes, d - 1, False))
        if c == 1 and d > 0:
            return ("or", self.cond(scopes, d - 1, may_try), self.cond(scopes, d - 1, False))
        if c == 2 and d > 0:
            return ("not", self.cond(scopes, d - 1, may_try))
        return ("cmp", self.r.choice(["<", ">", "==", "!=", "<=", ">="]), self.expr(scopes, 1, may_try), self.expr(scopes, 0, False))

    def leave(self, ret, loop, scopes, may_try):
        """A statement that leaves the block: what the place allows. None in a defer outside loops."""
        ways = (["break", "continue"] * 2 if loop else []) + (["return"] if ret else [])
        way = self.r.choice(ways) if ways else None
        if way == "return":
            return self.ret(ret, scopes, may_try)
        return [way] if way else None

    def ret(self, ret, scopes, may_try):
        if ret == "void":
            return ["return", None]
        if ret in ("err", "generr") and self.r.random() < 0.35:
            return ["fail", self.r.randrange(3)]
        return ["return", ("generic",) if ret.startswith("gen") else self.expr(scopes, 2, may_try)]

    def block(self, scopes, d, ret, loop, size=None, first=None):
        """ret: how the function returns, None inside a defer. loop: inside a loop of this body."""
        scope = dict(first or {})
        scopes = scopes + [scope]
        out = []
        for _ in range(size if size is not None else self.r.choice([1, 1, 2, 2, 3])):
            out.append(self.stmt(scopes, d, ret, loop))
        if self.r.random() < (0.35 if loop else 0.12):
            s = self.leave(ret, loop, scopes, 2 if ret in ("err", "generr") else 1)
            if s:
                out.append(s)
                if self.r.random() < 0.1:
                    out.append(self.stmt(scopes, 0, ret, loop))
        return out

    def stmt(self, scopes, d, ret, loop):
        may_try = 2 if ret in ("err", "generr") else 1
        c = self.r.randrange(20) if d > 0 else self.r.randrange(8)
        if c <= 2:
            return ["print", self.expr(scopes, 2, may_try)]
        if c <= 4:
            n = self.pick(scopes, True)
            return ["set", n, self.expr(scopes, 2, may_try)] if n else ["print", ("tick",)]
        if c <= 6:
            free = [n for n in NAMES if n not in scopes[-1]]
            if not free:
                return ["print", ("lit", 1)]
            n, e, m = self.r.choice(free), self.expr(scopes, 2, may_try), self.r.random() < 0.7
            if ("var", n) in flat(e):  # let a = a + 1: the new a hides the old one there
                e = ("lit", 5)
            scopes[-1][n] = m
            return ["let", n, m, e]
        if c == 7:
            return self.r.choice([["aset", self.expr(scopes, 1, may_try), self.expr(scopes, 1, may_try)], ["fset", self.r.choice("xy"), self.expr(scopes, 1, may_try)]])
        if c <= 10:
            arms = [(self.cond(scopes, 1, may_try if k == 0 else 0), self.block(scopes, d - 1, ret, loop)) for k in range(self.r.choice([1, 1, 2, 3]))]
            return ["if", arms, self.block(scopes, d - 1, ret, loop) if self.r.random() < 0.5 else None]
        if c == 11:
            return ["while", self.fresh("w"), self.r.randrange(1, 5), self.cond(scopes, 1, False), self.block(scopes, d - 1, ret, True)]
        if c == 12:
            n = self.r.choice(NAMES + ["_i"])
            return ["for", n, self.expr(scopes, 0, may_try), self.expr(scopes, 1, may_try), self.block(scopes, d - 1, ret, True, first={n: False})]
        if c == 13:
            n = self.r.choice(NAMES)
            return ["each", n, self.r.choice(["arr", "arr[1..4]", "arr[0..2]"]), self.block(scopes, d - 1, ret, True, first={n: False})]
        if c == 14:
            arms = self.r.sample(range(3), self.r.choice([1, 2, 3, 3]))
            return ["switch", self.expr(scopes, 1, may_try), [(k, self.block(scopes, d - 1, ret, loop)) for k in arms], self.block(scopes, d - 1, ret, loop) if len(arms) < 3 else None]
        if c == 15:
            call = self.call(scopes, ["err", "generr"], 1) or ("call", "fz_check", self.expr(scopes, 1, False), None, 0)
            n = self.r.choice(NAMES + ["_"])
            ok = self.block(scopes, d - 1, ret, loop, first={} if n == "_" or call[3] else {n: False})
            return ["union", call, n, ok, self.block(scopes, d - 1, ret, loop)]
        if c == 16:
            call = self.call(scopes, ["void", "gen", "err", "generr"], 1)
            return ["do", call, self.r.random() < 0.5 and may_try == 2] if call else ["print", ("tick",)]
        if c == 17:
            return ["scope", self.block(scopes, d - 1, ret, loop)]
        return ["defer", self.block(scopes, d - 1, None, False, size=self.r.choice([1, 1, 2]))]


def flat(e):
    out = [e]
    for x in e:
        if isinstance(x, tuple):
            out += flat(x)
    return out


def generate(seed):
    g = Gen(random.Random(seed))
    for i in range(g.r.randrange(1, 4)):
        ret = g.r.choice(["int", "int", "err", "err", "void", "gen", "generr"])
        top = {"n": False}
        body = g.block([], 3, ret, False, size=g.r.randrange(2, 6), first=top)
        body.append(g.ret(ret, [top], 1))
        g.fns.append(Fn("f%d" % i, ret, body))
    calls = [(f.name, g.r.randrange(12), g.r.choice(sorted(GENERIC)), g.r.randrange(9)) for f in g.fns for _ in range(2)]
    return g.fns, calls


# ---------------------------------------------------------------------------------------
# source text

def ex(e):
    k = e[0]
    if k == "lit":
        return str(e[1])
    if k == "var":
        return e[1]
    if k == "generic":
        return "g"
    if k == "bin":
        if e[1] == "-":
            return "((%s + %d - %s) %% %d)" % (ex(e[2]), MOD, ex(e[3]), MOD)
        return "((%s %s %s) %% %d)" % (ex(e[2]), e[1], ex(e[3]), MOD)
    if k == "say":
        return "fz_say(%s)" % ex(e[1])
    if k == "tick":
        return "fz_tick(p)"
    if k == "check":
        return "(try fz_check(%s))" % ex(e[2]) if e[1] == "try" else "(fz_check(%s) catch %s)" % (ex(e[2]), ex(e[3]))
    if k == "elem":
        return "arr[(%s %% 5).as(usize)]" % ex(e[1])
    if k == "field":
        return "s.%s" % e[1]
    if k == "div":
        return "(%s / (%s %% 6))" % (ex(e[1]), ex(e[2]))
    if k == "call":
        if e[1] == "fz_check":
            return "fz_check(%s)" % ex(e[2])
        if e[3]:
            return "%s<%s>(%s, p, %s)" % (e[1], e[3], ex(e[2]), GENERIC[e[3]][0] % e[4])
        return "%s(%s, p)" % (e[1], ex(e[2]))
    if k in ("and", "or"):
        return "(%s %s %s)" % (ex(e[1]), "&&" if k == "and" else "||", ex(e[2]))
    if k == "not":
        return "!%s" % ex(e[1])
    return "(%s %s %s)" % (ex(e[2]), e[1], ex(e[3]))


def text(block, ret, rets, ind):
    out = []

    def body(b, extra=()):
        return "{\n" + "".join("    " * (ind + 1) + x + "\n" for x in extra) + text(b, ret, rets, ind + 1) + "    " * ind + "}"
    for s in block:
        k = s[0]
        if k == "print":
            t = "print(%s);" % ex(s[1])
        elif k == "set":
            t = "%s = %s;" % (s[1], ex(s[2]))
        elif k == "let":
            t = "let %s%s: i32 = %s;" % ("mut " if s[2] else "", s[1], ex(s[3]))
        elif k == "aset":
            t = "arr[(%s %% 4).as(usize)] = %s;" % (ex(s[1]), ex(s[2]))
        elif k == "fset":
            t = "s.%s = %s;" % (s[1], ex(s[2]))
        elif k == "if":
            t = " else ".join("if %s %s" % (ex(c), body(b)) for c, b in s[1]) + (" else " + body(s[2]) if s[2] is not None else "")
        elif k == "while":
            t = "let mut %s: i32 = 0;\n%swhile %s < %d && %s %s" % (s[1], "    " * ind, s[1], s[2], ex(s[3]), body(s[4], ["%s = %s + 1;" % (s[1], s[1])]))
        elif k == "for":
            t = "for %s in %s..(%s %% 5).as(i32) %s" % (s[1], ex(s[2]), ex(s[3]), body(s[4]))
        elif k == "each":
            t = "for %s in %s %s" % (s[1], s[2], body(s[3]))
        elif k == "switch":
            arms = ["K.%s => %s" % (KINDS[i], body(b)) for i, b in s[2]] + (["_ => " + body(s[3])] if s[3] is not None else [])
            t = "match fz_kind(%s) { %s }" % (ex(s[1]), ", ".join(arms))
        elif k == "union":
            n = s[2] if s[2] == "_" or not s[1][3] else "got"
            t = "match %s { Ok(%s) => %s, Err(err) => %s }" % (ex(s[1]), n, body(s[3], ["print(got);"] if n == "got" else []), body(s[4], ["print(err.as(u32));"]))
        elif k == "do":
            r = rets.get(s[1][1])
            c = ex(s[1])
            if r == "void":
                t = c + ";"
            elif r in ("err", "generr"):
                t = "print(try %s);" % c if s[2] else "print(%s catch %s);" % (c, GENERIC[s[1][3]][0] % 8 if s[1][3] else "8")
            else:
                t = "print(%s);" % c
        elif k == "scope":
            t = "unsafe " + body(s[1])
        elif k == "defer":
            t = "defer " + (text(s[1], ret, rets, 0).strip() if len(s[1]) == 1 and s[1][0][0] in ("print", "set") else body(s[1]))
        elif k == "fail":
            t = "return Err(E.%s);" % ERRORS[s[1]]
        elif k == "return":
            t = "return;" if s[1] is None else ("return Ok(%s);" if ret in ("err", "generr") else "return %s;") % ex(s[1])
        else:
            t = k + ";"
        out.append("    " * ind + t + "\n")
    return "".join(out)


TYPES = {"int": " -> i32", "err": " -> i32!E", "void": "", "gen": " -> T", "generr": " -> T!E"}


def render(prog):
    fns, calls = prog
    rets = {f.name: f.ret for f in fns}
    out = [PRELUDE]
    for f in fns:
        g = f.ret.startswith("gen")
        out.append("fn %s%s(n: i32, p: *mut i32%s)%s {\n    let mut arr: [4]i32 = [3, 1, 4, 1];\n    let mut s: P = P { x: 2, y: 7 };\n%s}\n\n"
                   % (f.name, "<T>" if g else "", ", g: T" if g else "", TYPES[f.ret], text(f.body, f.ret, rets, 1)))
    out.append("fn main() {\n    let mut ticks: i32 = 0;\n")
    for name, n, t, v in calls:
        r = rets[name]
        c = "%s<%s>(%d, &mut ticks, %s)" % (name, t, n, GENERIC[t][0] % v) if r.startswith("gen") else "%s(%d, &mut ticks)" % (name, n)
        if r == "void":
            out.append("    %s;\n" % c)
        elif r in ("err", "generr"):
            out.append("    match %s { Ok(v) => print(v), Err(e) => print(e.as(u32)), }\n" % c)
        else:
            out.append("    print(%s);\n" % c)
    return "".join(out) + "    print(ticks);\n}\n"


# ---------------------------------------------------------------------------------------
# interpreter

class Leave(Exception):
    def __init__(self, way, value=None):
        self.way, self.value = way, value


class Panic(Exception):
    pass


class TooLong(Exception):
    pass


class Run:
    def __init__(self, fns):
        self.fns, self.out, self.ticks, self.fuel = {f.name: f for f in fns}, [], 0, 4000

    def say(self, v):
        self.out.append(str(v))
        return v

    def check(self, n):
        if n % 4 == 1:
            return ("err", 1)
        return ("err", 2) if n % 7 == 3 else ("ok", n)

    def call(self, name, n, t, v):
        """The value; ("ok", value) or ("err", code) of a function that can fail."""
        f = self.fns[name]
        env = [{"n": [n], "arr": [[3, 1, 4, 1]], "s": [{"x": 2, "y": 7}], "g": [GENERIC[t][1](v) if f.ret.startswith("gen") else None]}]
        union = f.ret in ("err", "generr")
        try:
            self.block(f.body, env)
        except Leave as l:
            if l.way == "fail":
                return ("err", l.value)
            return ("ok", l.value) if union else l.value
        if f.ret != "void":
            raise KeyError("its return is gone")
        return None

    def get(self, env, n):
        for s in reversed(env):
            if n in s:
                return s[n]
        raise KeyError(n)

    def ev(self, e, env):
        self.fuel -= 1
        if self.fuel < 0:
            raise TooLong()
        k = e[0]
        if k == "lit":
            return e[1]
        if k == "var":
            return self.get(env, e[1])[0]
        if k == "generic":
            return self.get(env, "g")[0]
        if k == "bin":
            a, b = self.ev(e[2], env), self.ev(e[3], env)
            return (a + b if e[1] == "+" else a * b if e[1] == "*" else a + MOD - b) % MOD
        if k == "say":
            return self.say(self.ev(e[1], env))
        if k == "tick":
            self.ticks += 1
            return self.ticks
        if k == "check":
            r = self.check(self.ev(e[2], env))
            if r[0] == "ok":
                return r[1]
            if e[1] == "try":
                raise Leave("fail", r[1])
            return self.ev(e[3], env)
        if k == "elem":
            i = self.ev(e[1], env) % 5
            if i >= 4:
                raise Panic("slice index out of bounds")
            return self.get(env, "arr")[0][i]
        if k == "field":
            return self.get(env, "s")[0][e[1]]
        if k == "div":
            a, b = self.ev(e[1], env), self.ev(e[2], env) % 6
            if b == 0:
                raise Panic("division by zero")
            return a // b
        if k == "call":
            n = self.ev(e[2], env)
            return self.check(n) if e[1] == "fz_check" else self.call(e[1], n, e[3] or "i32", e[4])
        if k == "and":
            return self.ev(e[1], env) and self.ev(e[2], env)
        if k == "or":
            return self.ev(e[1], env) or self.ev(e[2], env)
        if k == "not":
            return not self.ev(e[1], env)
        a, b = self.ev(e[2], env), self.ev(e[3], env)
        return {"<": a < b, ">": a > b, "==": a == b, "!=": a != b, "<=": a <= b, ">=": a >= b}[e[1]]

    def block(self, b, env, first=None):
        env = env + [dict(first or {})]
        defers = []
        try:
            for s in b:
                if s[0] == "defer":
                    defers.append((s[1], [dict(x) for x in env]))  # the names visible here, not their values
                else:
                    self.stmt(s, env)
        except (Panic, TooLong):
            defers = []
            raise
        finally:
            for body, seen in reversed(defers):
                self.block(body, seen)

    def loop(self, b, env, first=None):
        """False when the loop ends."""
        try:
            self.block(b, env, first)
        except Leave as l:
            if l.way == "break":
                return False
            if l.way != "continue":
                raise
        return True

    def stmt(self, s, env):
        k = s[0]
        self.fuel -= 1
        if k == "print":
            self.say(self.ev(s[1], env))
        elif k == "set":
            v = self.ev(s[2], env)
            self.get(env, s[1])[0] = v
        elif k == "let":
            env[-1][s[1]] = [self.ev(s[3], env)]
        elif k == "aset":
            v = self.ev(s[2], env)
            self.get(env, "arr")[0][self.ev(s[1], env) % 4] = v
        elif k == "fset":
            v = self.ev(s[2], env)
            self.get(env, "s")[0][s[1]] = v
        elif k == "if":
            for c, b in s[1]:
                if self.ev(c, env):
                    return self.block(b, env)
            if s[2] is not None:
                self.block(s[2], env)
        elif k == "while":
            c = 0
            while c < s[2] and self.ev(s[3], env):
                c += 1
                if not self.loop(s[4], env):
                    break
        elif k == "for":
            lo, hi = self.ev(s[2], env), self.ev(s[3], env) % 5
            for i in range(lo, hi):
                if not self.loop(s[4], env, {s[1]: [i]}):
                    break
        elif k == "each":
            a = self.get(env, "arr")[0]
            for i in {"arr": range(4), "arr[1..4]": range(1, 4), "arr[0..2]": range(2)}[s[2]]:
                if not self.loop(s[3], env, {s[1]: [a[i]]}):
                    break
        elif k == "switch":
            v = self.ev(s[1], env) % 3
            self.block(dict(s[2]).get(v, s[3]), env)
        elif k == "union":
            r = self.ev(s[1], env)
            if r[0] == "ok":
                if s[1][3] and s[2] != "_":
                    self.say(r[1])
                self.block(s[3], env, {} if s[2] == "_" or s[1][3] else {s[2]: [r[1]]})
            else:
                self.say(r[1])
                self.block(s[4], env)
        elif k == "do":
            r = self.ev(s[1], env)
            ret = self.fns[s[1][1]].ret
            if ret in ("err", "generr"):
                if r[0] == "err" and s[2]:
                    raise Leave("fail", r[1])
                self.say(r[1] if r[0] == "ok" else GENERIC[s[1][3]][1](8) if s[1][3] else 8)
            elif ret != "void":
                self.say(r)
        elif k == "scope":
            self.block(s[1], env)
        elif k == "fail":
            raise Leave("fail", s[1])
        elif k == "return":
            raise Leave("return", None if s[1] is None else self.ev(s[1], env))
        else:
            raise Leave(k)


def expected(prog):
    """(stdout, the message of the panic it ends with or ""), or None for a program that runs too
    long or, while a finding is minimized, misses a name or a return."""
    fns, calls = prog
    run = Run(fns)
    panic = ""
    try:
        for name, n, t, v in calls:
            r = run.call(name, n, t, v)
            if run.fns[name].ret != "void":
                run.say(r[1] if isinstance(r, tuple) else r)
        run.say(run.ticks)
    except Panic as x:
        panic = str(x)
    except (TooLong, RecursionError, KeyError):
        return None
    return "".join(x + "\n" for x in run.out), panic


# ---------------------------------------------------------------------------------------
# smaller programs, for minimizing a finding

def smaller_blocks(b):
    for i, s in enumerate(b):
        yield b[:i] + b[i + 1:]
        subs = {"if": lambda: [x[1] for x in s[1]] + ([s[2]] if s[2] is not None else []), "while": lambda: [s[4]], "for": lambda: [s[4]], "each": lambda: [s[3]],
                "switch": lambda: [x[1] for x in s[2]] + ([s[3]] if s[3] is not None else []), "union": lambda: [s[3], s[4]], "scope": lambda: [s[1]], "defer": lambda: [s[1]]}
        for sub in subs.get(s[0], list)():
            yield b[:i] + sub + b[i + 1:]
            for less in smaller_blocks(sub):
                yield b[:i] + [swap(s, sub, less)] + b[i + 1:]


def swap(s, old, new):
    if s is old:
        return new
    if isinstance(s, list):
        return [swap(x, old, new) for x in s]
    if isinstance(s, tuple):
        return tuple(swap(x, old, new) for x in s)
    return s


def smaller(prog):
    fns, calls = prog
    for i in range(len(calls)):
        yield fns, calls[:i] + calls[i + 1:]
    for i, f in enumerate(fns):
        yield fns[:i] + fns[i + 1:], [c for c in calls if c[0] != f.name]
        for b in smaller_blocks(f.body):
            yield fns[:i] + [Fn(f.name, f.ret, b)] + fns[i + 1:], calls
