"""Random programs for the order of evaluation, with a model that predicts their output.

The rules (docs/syntax.html, Order): operands are evaluated left to right, with or without a try,
catch, slice or index of a call's result among them; in an assignment the value comes first, then
the place; an array or struct passed by value is copied where it stands; an index, a slice or & of
an array is the array itself, not a copy. Calls print, change variables through pointers and
slices, or fail. Every expression is a pair: its source, and a function that evaluates it on the
model's state and records what is printed.
"""

import random

PRELUDE = '''struct S { v: [4]i32, k: i32 }
struct N { b: [8]u8, s: string }
struct G { rows: [2]S }
enum E { Bad }

fn fz_n(x: i32) -> i32 { print(x); return x; }
fn fz_ix(x: usize) -> usize { print(x); return x; }
fn fz_ok(x: i32) -> i32!E { print(x); return Ok(x); }
fn fz_no(x: i32) -> i32!E { print(x); return Err(E.Bad); }
fn fz_okix(x: usize) -> usize!E { print(x); return Ok(x); }
fn fz_inc(p: *mut i32) -> i32 { *p = *p + 10; return *p; }
fn fz_tryinc(p: *mut i32) -> i32!E { *p = *p + 10; return Ok(*p); }
fn fz_put(r: []i32, i: usize, v: i32) -> i32 { r[i] = v; return v; }
fn fz_tryput(r: []i32, i: usize, v: i32) -> i32!E { r[i] = v; return Ok(v); }
fn fz_mk(x: i32) -> S { print(x); return S { v: [x, x + 1, x + 2, x + 3], k: x }; }
fn fz_id(p: *mut S) -> *mut S { print(77); return p; }
fn fz_three(a: i32, b: i32, c: i32) -> i32 { return a * 100 + b * 10 + c; }
fn fz_sum(x: i32, a: [4]i32, y: i32) -> i32 { return x + a[0] + a[1] * 2 + a[2] * 3 + a[3] * 4 + y; }
fn fz_ends(r: []i32, x: i32) -> i32 { return r[0] + r[r.len - 1] * 2 + x; }
fn fz_by(s: *S, x: i32) -> i32 { return s.k + s.v[1] + x; }
fn fz_text(x: i32) -> string { print(x); return "abcdefgh"; }
fn fz_name(x: i32) -> N { print(x); return N { b: [97, 98, 99, 100, 101, 102, 103, 104], s: "abcdefgh" }; }
fn fz_idn(p: *mut N) -> *mut N { print(66); return p; }
fn fz_str(s: string, x: i32) -> i32 { return s[0].as(i32) + s.len.as(i32) * 3 + x; }

fn fz_run() -> i32!E {
    let mut x: i32 = 3;
    let mut y: i32 = 5;
    let mut a: [4]i32 = [1, 2, 3, 4];
    let w: []i32 = a[0..4];
    let mut s: S = S { v: [5, 6, 7, 8], k: 9 };
    let p: *mut S = &mut s;
    let mut m: N = N { b: [97, 98, 99, 100, 101, 102, 103, 104], s: "abcdefgh" };
    let mut g: G = G { rows: [S { v: [1, 1, 1, 1], k: 1 }, S { v: [2, 2, 2, 2], k: 2 }] };
'''
EPILOGUE = '''    print(x);
    print(y);
    print(s.k);
    for i in 0..4 { print(a[i]); print(s.v[i]); print(g.rows[0].v[i]); print(g.rows[1].v[i]); }
    return Ok(0);
}

fn main() {
    let r: i32 = fz_run() catch 1;
    print(r);
}
'''


class State:
    def __init__(self):
        self.out, self.x, self.y, self.a = [], 3, 5, [1, 2, 3, 4]
        self.s = {"v": [5, 6, 7, 8], "k": 9}
        self.g = [{"v": [1] * 4, "k": 1}, {"v": [2] * 4, "k": 2}]

    def say(self, v):
        self.out.append(str(v))
        return v

    def inc(self):
        self.x += 10
        return self.x


def weigh(x, a, y):
    return x + a[0] + a[1] * 2 + a[2] * 3 + a[3] * 4 + y


class Gen:
    def __init__(self, rng):
        self.rng = rng

    def index(self, k, plain=False):
        """k as an index or bound: a literal, or the result of a call that prints it."""
        ways = ["%d", "fz_ix(%d)"] if plain else ["%d", "fz_ix(%d)", "(try fz_okix(%d))", "(fz_okix(%d) catch 0)"]
        way = self.rng.choice(ways)
        return way % k, (lambda st: k) if way == "%d" else (lambda st: st.say(k))

    def array(self, plain=False):
        """(source, function that gives the list) of a place that is a [4]i32"""
        c = self.rng.randrange(5)
        if c == 0:
            return "a", lambda st: st.a
        if c == 1:
            return "s.v", lambda st: st.s["v"]
        if c == 2:
            return "p.v", lambda st: st.s["v"]
        if c == 3:
            src, at = self.index(self.rng.randrange(2), plain)
            return "g.rows[%s].v" % src, lambda st: st.g[at(st)]["v"]
        return "fz_id(p).v", lambda st: (st.say(77), st.s["v"])[1]

    def text(self):
        """(source, effect) of a string or array of bytes that reads abcdefgh"""
        k = self.rng.randrange(10)
        return self.rng.choice([("fz_text(%d)" % k, lambda st: st.say(k)), ("fz_name(%d).b" % k, lambda st: st.say(k)),
                                ("fz_name(%d).s" % k, lambda st: st.say(k)), ("fz_idn(&mut m).b", lambda st: st.say(66)),
                                ("fz_idn(&mut m).s", lambda st: st.say(66)), ("m.b", lambda st: 0), ("m.s", lambda st: 0)])

    def leaf(self):
        k = self.rng.randrange(10)
        return self.rng.choice([(str(k), lambda st: k), ("x", lambda st: st.x), ("y", lambda st: st.y), ("p.k", lambda st: st.s["k"])])

    def plain(self):
        """An expression without try, catch or temporaries: what a condition may hold anywhere."""
        c = self.rng.randrange(5)
        e, fe = self.leaf()
        if c == 0:
            return "fz_n(%s)" % e, lambda st: st.say(fe(st))
        if c == 1:
            return "fz_inc(&mut x)", lambda st: st.inc()
        a, fa = self.array(plain=True)
        if c == 2:
            i, fi = self.index(self.rng.randrange(4), plain=True)
            return "%s[%s]" % (a, i), lambda st: (lambda l: l[fi(st)])(fa(st))
        if c == 3:
            return "fz_sum(1, %s, fz_n(%s))" % (a, e), lambda st: (lambda l: weigh(1, l, st.say(fe(st))))(list(fa(st)))
        return e, fe

    def expr(self, d):
        """(source, function that evaluates it) of an i32 expression of depth d at most"""
        if d == 0:
            return self.leaf()
        c = self.rng.randrange(19)
        e, fe = self.expr(d - 1)
        q, fq = self.expr(d - 1)
        if c == 0:
            return self.leaf()
        if c <= 2:
            a, fa = self.array()
            i, fi = self.index(self.rng.randrange(4))
            return "%s[%s]" % (a, i), lambda st: (lambda l: l[fi(st)])(fa(st))
        if c == 3:
            i, fi = self.index(self.rng.randrange(4))
            return "w[%s]" % i, lambda st: st.a[fi(st)]
        if c == 4:
            return self.rng.choice(["fz_n(%s)", "(try fz_ok(%s))"]) % e, lambda st: st.say(fe(st))
        if c == 5:
            return self.rng.choice(["fz_inc(&mut x)", "(try fz_tryinc(&mut x))", "(fz_tryinc(&mut x) catch 0)"]), lambda st: st.inc()
        if c == 6:
            return "(fz_no(%s) catch %s)" % (e, q), lambda st: (st.say(fe(st)), fq(st))[1]
        if c <= 8:
            return "(%s + %s)" % (e, q), lambda st: fe(st) + fq(st)
        if c == 9:
            z, fz = self.expr(d - 1)
            return "(%s * 3 + (%s * 5 + %s * 7))" % (e, q, z), lambda st: fe(st) * 3 + fq(st) * 5 + fz(st) * 7
        if c == 10:
            z, fz = self.expr(d - 1)
            return "fz_three(%s, %s, %s)" % (e, q, z), lambda st: fe(st) * 100 + fq(st) * 10 + fz(st)
        a, fa = self.array()
        if c <= 12:
            return "fz_sum(%s, %s, %s)" % (e, a, q), lambda st: weigh(fe(st), list(fa(st)), fq(st))
        if c == 13:
            lo, hi = self.rng.randrange(2), self.rng.randrange(2, 5)
            (l, fl), (h, fh) = self.index(lo), self.index(hi)

            def ends(st):
                whole, frm, to, rest = fa(st), fl(st), fh(st), fe(st)
                return whole[frm] + whole[to - 1] * 2 + rest
            return "fz_ends(%s[%s..%s], %s)" % (a, l, h, e), ends
        if c == 14:
            i, fi = self.index(self.rng.randrange(4))
            return "fz_mk(%s).v[%s]" % (e, i), lambda st: st.say(fe(st)) + fi(st)
        if c == 15:
            return "fz_by(&fz_mk(%s), %s)" % (e, q), lambda st: 2 * st.say(fe(st)) + 1 + fq(st)
        if c == 16:
            k = self.rng.randrange(4)

            def put(st):
                whole, v = fa(st), fe(st)
                whole[k] = v
                return v
            return self.rng.choice(["fz_put(%s[0..4], %d, %s)", "(try fz_tryput(%s[0..4], %d, %s))"]) % (a, k, e), put
        t, ft = self.text()
        if c == 17:
            i, fi = self.index(self.rng.randrange(4))
            return "%s[%s].as(i32)" % (t, i), lambda st: (ft(st), 97 + fi(st))[1]
        lo, hi = self.rng.randrange(4), self.rng.randrange(4, 9)
        l, fl = self.rng.choice([("", lambda st: 0), self.index(lo)])
        h, fh = self.rng.choice([("", lambda st: 8), self.index(hi)])

        def part(st):
            ft(st)
            frm, to = fl(st), fh(st)
            return 97 + frm + (to - frm) * 3 + fe(st)
        return "fz_str(%s[%s..%s], %s)" % (t, l, h, e), part

    def statement(self, n):
        """(source line, effect); n names its variables"""
        c = self.rng.randrange(11)
        e, fe = self.expr(self.rng.randrange(1, 4))
        q, fq = self.expr(1)
        a, fa = self.array()
        i, fi = self.index(self.rng.randrange(4))
        if c <= 2:
            return "print(%s);" % e, lambda st: st.say(fe(st))
        if c == 9:
            t, ft = self.text()

            def line(st):
                u, v, _, w = fe(st), fq(st), ft(st), fe(st)
                st.say("%d %dabcdefgh%d" % (u, v, w))
            if t.endswith("s") and self.rng.random() < 0.5:
                return 'write(%s, " ", %s, %s, %s, "\\n");' % (e, q, t, e), line
            return 'print(%s, " ", %s, %s, %s);' % (e, q, t, e), line
        if c == 10:
            sign = self.rng.choice([1, -1])

            def add(st):  # the place once, then its value, then the operand
                whole, k = fa(st), fi(st)
                old = whole[k]
                whole[k] = old + sign * fe(st)
            return "%s[%s] %s= %s;" % (a, i, "+" if sign == 1 else "-", e), add
        if c == 3:
            def store(st):
                v = fe(st)
                whole = fa(st)
                whole[fi(st)] = v
            return "%s[%s] = %s;" % (a, i, e), store
        if c == 4:
            def through(st):
                whole = fa(st)
                k = fi(st)
                whole[k] = fe(st)
            return "let q%d: *mut i32 = &mut %s[%s]; *q%d = %s;" % (n, a, i, n, e), through
        if c == 5:
            def fields(st):
                u, v, k = fe(st), fq(st), fq(st)
                st.say(u + v * 2 + k * 3)
            return ("let t%d: S = S { v: [%s, 1, %s, 2], k: %s }; print(t%d.v[0] + t%d.v[2] * 2 + t%d.k * 3);"
                    % (n, e, q, q, n, n, n)), fields
        if c == 6:
            b, fb = self.array()

            def copy(st):
                v = list(fb(st))
                fa(st)[:] = v
            return "%s = %s;" % (a, b), copy
        if c == 7:
            j, fj = self.index(self.rng.randrange(2))

            def row(st):
                v = st.say(fe(st))
                st.g[fj(st)] = {"v": [v, v + 1, v + 2, v + 3], "k": v}
            return "g.rows[%s] = fz_mk(%s);" % (j, e), row
        u, fu = self.plain()
        v, fv = self.plain()
        k1, k2 = self.rng.randrange(12), self.rng.randrange(30)
        op = self.rng.choice(["&&", "||"])

        def test(st):
            left = fu(st) > k1
            return fv(st) > k2 if left == (op == "&&") else left
        if self.rng.random() < 0.5:
            return "if %s > %d %s %s > %d { print(1); }" % (u, k1, op, v, k2), lambda st: st.say(1) if test(st) else None

        def loop(st):
            left = 2
            while test(st):
                left -= 1
                if left == 0:
                    break
        return "let mut l%d: i32 = 2; while %s > %d %s %s > %d { l%d = l%d - 1; if l%d == 0 { break; } }" % (
            n, u, k1, op, v, k2, n, n, n), loop


def generate(seed):
    g = Gen(random.Random(seed))
    return [g.statement(n) for n in range(g.rng.randrange(1, 4))]


def expected(stmts):
    st = State()
    for _, effect in stmts:
        effect(st)
    for v in (st.x, st.y, st.s["k"]):
        st.say(v)
    for i in range(4):
        for whole in (st.a, st.s["v"], st.g[0]["v"], st.g[1]["v"]):
            st.say(whole[i])
    st.say(0)
    return "".join(l + "\n" for l in st.out)


def render(stmts):
    return PRELUDE + "".join("    %s\n" % line for line, _ in stmts) + EPILOGUE
