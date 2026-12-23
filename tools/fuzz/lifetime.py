"""Random arena-lifetime programs for the oC validator, each labeled with its ground truth.

A program is a tree of statements (the classes below). The same tree is
  - rendered as oC source (render), and
  - executed abstractly (label) to find out what the validator should say:
      SAFE         no path uses a pointer or string after its arena was reset or freed;
      UNSAFE       the path that actually runs does (so running it must fault under
                   --arena-poison);
      PATH_UNSAFE  only a path that does not run does. A checker that does not evaluate
                   conditions must still reject it, because in general they depend on input.
    It also gives the exact stdout of a correct run, a second oracle for SAFE programs.

"Use" means any mention of the variable, a copy included: that is the validator's rule.
Conditions are bool variables with constant values and loops have constant trip counts, so
the actual path is known; for the static label, every if goes both ways and every loop runs
until no new state turns up. break and continue end the iteration on the path that takes them.
"""

import random

SAFE, UNSAFE, PATH_UNSAFE = "safe", "unsafe", "path-unsafe"


class Stmt:
    def children(self):
        """The statement lists nested in this statement (for the minimizer)."""
        return []


class NewArena(Stmt):
    def __init__(self, a): self.a = a
    def render(self, ind): return [ind + "let mut %s: Arena = arena_init(4096);" % self.a]


class LetCond(Stmt):
    def __init__(self, c, value): self.c, self.value = c, value
    def render(self, ind): return [ind + "let %s: bool = %s;" % (self.c, "true" if self.value else "false")]


class LetPtr(Stmt):
    """let mut v: MutBytes = <alloc from arena a>; bytes_set(v, 0, k);  via: how it is allocated."""
    def __init__(self, v, a, k, via=None, cond=None):
        self.v, self.a, self.k, self.via, self.cond = v, a, k, via, cond

    def call(self):
        if self.via is None:
            return "arena_bytes(&mut %s, 16)" % self.a
        if self.via == "fz_fresh":
            return "fz_fresh(&mut %s, %s)" % (self.a, self.cond)
        return "%s(&mut %s)" % (self.via, self.a)

    def render(self, ind):
        return [ind + "let mut %s: MutBytes = %s;" % (self.v, self.call()), ind + "bytes_set(%s, 0, %d);" % (self.v, self.k)]


class Realloc(LetPtr):
    """v = <alloc from arena a>; bytes_set(v, 0, k);  (v is declared already)"""
    def render(self, ind):
        return [ind + "%s = %s;" % (self.v, self.call()), ind + "bytes_set(%s, 0, %d);" % (self.v, self.k)]


class CopyVar(Stmt):
    """dst = src;  (between two buffer or string variables)"""
    def __init__(self, dst, src): self.dst, self.src = dst, src
    def render(self, ind): return [ind + "%s = %s;" % (self.dst, self.src)]


class LetPick(Stmt):
    """let mut v: MutBytes = fz_pick(&mut a, &mut b, cond); bytes_set(v, 0, k);"""
    def __init__(self, v, a, b, cond, k):
        self.v, self.a, self.b, self.cond, self.k = v, a, b, cond, k

    def render(self, ind):
        return [
            ind + "let mut %s: MutBytes = fz_pick(&mut %s, &mut %s, %s);" % (self.v, self.a, self.b, self.cond),
            ind + "bytes_set(%s, 0, %d);" % (self.v, self.k),
        ]


class LetLocal(Stmt):
    def __init__(self, x, val): self.x, self.val = x, val
    def render(self, ind): return [ind + "let mut %s: i32 = %d;" % (self.x, self.val)]


class LetRef(Stmt):
    def __init__(self, r, x): self.r, self.x = r, x
    def render(self, ind): return [ind + "let mut %s: *i32 = &%s;" % (self.r, self.x)]


class RebindRef(Stmt):
    def __init__(self, r, x): self.r, self.x = r, x
    def render(self, ind): return [ind + "%s = &%s;" % (self.r, self.x)]


class MutLocal(Stmt):
    def __init__(self, x): self.x = x
    def render(self, ind): return [ind + "fz_bump(&mut %s);" % self.x]


class UseRef(Stmt):
    def __init__(self, r): self.r = r
    def render(self, ind): return [ind + "print(*%s);" % self.r]


class LetStr(Stmt):
    """let mut v: string = str_concat(&mut a, "lit", <src or "lit2">);  or through fz_str, or the
    bytes of a struct in the arena, behind a call's pointer (fz_box)."""
    def __init__(self, v, a, lit, src=None, via=None):
        self.v, self.a, self.lit, self.src, self.via = v, a, lit, src, via

    def render(self, ind):
        second = self.src if self.src else '"%s"' % self.lit[::-1]
        if self.via == "fz_box":
            return [ind + "let %sb: *mut FzBox = fz_box(&mut %s, %d);" % (self.v, self.a, ord(self.lit[0])),
                    ind + "let mut %s: string = fz_boxed(%sb).b[0..2];" % (self.v, self.v)]
        if self.via == "fz_str":
            first = self.src if self.src else '"%s"' % self.lit
            return [ind + "let mut %s: string = fz_str(&mut %s, %s);" % (self.v, self.a, first)]
        return [ind + 'let mut %s: string = str_concat(&mut %s, "%s", %s);' % (self.v, self.a, self.lit, second)]


class LetHolder(Stmt):
    def __init__(self, h, p, s): self.h, self.p, self.s = h, p, s
    def render(self, ind): return [ind + "let mut %s: FzHolder = FzHolder { p: %s, s: %s };" % (self.h, self.p, self.s)]


def norm(cell):
    """The cell itself: h0q is a pointer to holder h0, so h0q.p is h0.p."""
    return cell.replace("q.", ".") if cell.startswith("h") else cell


class LetHolderPtr(Stmt):
    """let h0q: *mut FzHolder = &mut h0;  or through a function that returns its argument"""
    def __init__(self, h, via=None): self.h, self.via = h, via

    def render(self, ind):
        ref = "fz_same(&mut %s)" % self.h if self.via else "&mut %s" % self.h
        return [ind + "let %sq: *mut FzHolder = %s;" % (self.h, ref)]


class Keep(Stmt):
    """fz_keep_p(h, v) / fz_keep_s(h, s): h.p = v or h.s = s in a callee; h: &mut h0 or h0q"""
    def __init__(self, h, field, src, ref): self.h, self.field, self.src, self.ref, self.via = h, field, src, ref, "fz_keep_" + field
    def render(self, ind): return [ind + "%s(%s, %s);" % (self.via, self.ref, self.src)]


class Fill(Stmt):
    """h.s = a string that the callee allocates from arena a, one way or another"""
    def __init__(self, h, a, ref, via): self.h, self.a, self.ref, self.via = h, a, ref, via
    def render(self, ind): return [ind + "%s(%s, &mut %s);" % (self.via, self.ref, self.a)]


class LetCtx(Stmt):
    def __init__(self, k, a): self.k, self.a = k, a
    def render(self, ind): return [ind + "let mut %s: FzCtx = FzCtx { a: &mut %s, n: 1 };" % (self.k, self.a)]


class Say(Stmt):
    """v = fz_say(&mut k);  a string from the arena behind k"""
    via = "fz_say"
    def __init__(self, v, k, a): self.v, self.k, self.a = v, k, a
    def render(self, ind): return [ind + "%s = fz_say(&mut %s);" % (self.v, self.k)]


class LetArr(Stmt):
    def __init__(self, r, cells): self.r, self.cells = r, cells
    def render(self, ind): return [ind + "let mut %s: [2]MutBytes = [%s, %s];" % (self.r, self.cells[0], self.cells[1])]


class LetView(Stmt):
    """let mut v: string = fz_view(src);  a view of src (its first byte), not a copy: it lives
    exactly as long as src's arena."""
    def __init__(self, v, src): self.v, self.src = v, src
    def render(self, ind): return [ind + "let mut %s: string = fz_view(%s);" % (self.v, self.src)]


class LetSplit(Stmt):
    """let mut t: []string = str_split(&mut fzj, src, "a");  its parts are views of src, so it
    lives as long as src's arena (fzj, which holds only the slice, is never reset)."""
    def __init__(self, t, src): self.t, self.src = t, src
    def render(self, ind): return [ind + 'let mut %s: []string = str_split(&mut fzj, %s, "a");' % (self.t, self.src)]


class LetStrArr(Stmt):
    """let mut q: [2]string = [s0, s1];  (strings that may come from different arenas)"""
    def __init__(self, q, cells): self.q, self.cells = q, cells
    def render(self, ind): return [ind + "let mut %s: [2]string = [%s, %s];" % (self.q, self.cells[0], self.cells[1])]


class UseArr(Stmt):
    """A [2]string array passed to a function: as a slice, by value, or by pointer. Any
    mention of the array uses both elements (the validator tracks it as a whole)."""
    def __init__(self, q, via): self.q, self.via = q, via

    def render(self, ind):
        if self.via == "fz_total":
            return [ind + "print(fz_total(%s[0..2]));" % self.q]
        if self.via == "fz_firsts":
            return [ind + "print(fz_firsts(%s));" % self.q]
        if self.via == "str_join_slice":
            return [ind + 'print(str_join_slice(&mut fzj, %s[0..2], "-"));' % self.q]
        return [ind + "print(fz_ptrs(&%s));" % self.q]


class Reset(Stmt):
    """arena_reset(&mut a), or fz_reset_if(&mut a, cond) when cond is set."""
    def __init__(self, a, cond=None): self.a, self.cond = a, cond

    def render(self, ind):
        if self.cond:
            return [ind + "fz_reset_if(&mut %s, %s);" % (self.a, self.cond)]
        return [ind + "arena_reset(&mut %s);" % self.a]


class Deinit(Stmt):
    def __init__(self, a): self.a = a
    def render(self, ind): return [ind + "arena_deinit(&mut %s);" % self.a]


class Use(Stmt):
    """print(<cell>), reading through it: p[0], s, h.p[0], r[i][0]; or through a helper."""
    def __init__(self, cell, kind, via=None): self.cell, self.kind, self.via = cell, kind, via

    def render(self, ind):
        if self.via == "fz_first":                    # cell is "h.p"
            return [ind + "print(fz_first(&%s));" % self.cell.split(".")[0]]
        if self.via == "fz_len":
            return [ind + "print(fz_len(%s));" % self.cell]
        if self.kind == "parts":
            return [ind + "print(%s.len);" % self.cell]
        if self.kind == "ptr":
            return [ind + "print(bytes_get(%s, 0));" % self.cell]
        return [ind + "print(%s);" % self.cell]


class Store(Stmt):
    """h.p = v; h.s = s; r[i] = v;"""
    def __init__(self, dst, src): self.dst, self.src = dst, src
    def render(self, ind): return [ind + "%s = %s;" % (self.dst, self.src)]


class If(Stmt):
    def __init__(self, c, then, els): self.c, self.then, self.els = c, then, els
    def children(self): return [self.then, self.els]

    def render(self, ind):
        out = [ind + "if %s {" % self.c]
        for s in self.then:
            out += s.render(ind + "    ")
        if self.els:
            out.append(ind + "} else {")
            for s in self.els:
                out += s.render(ind + "    ")
        out.append(ind + "}")
        return out


class While(Stmt):
    def __init__(self, i, n, body): self.i, self.n, self.body = i, n, body
    def children(self): return [self.body]

    def render(self, ind):
        out = [ind + "let mut %s: i32 = 0;" % self.i, ind + "while %s < %d {" % (self.i, self.n)]
        for s in self.body:
            out += s.render(ind + "    ")
        out += [ind + "    %s = %s + 1;" % (self.i, self.i), ind + "}"]
        return out


class ForRange(Stmt):
    def __init__(self, i, n, body): self.i, self.n, self.body = i, n, body
    def children(self): return [self.body]

    def render(self, ind):
        out = [ind + "for %s in 0..%d {" % (self.i, self.n)]
        for s in self.body:
            out += s.render(ind + "    ")
        out.append(ind + "}")
        return out


class Exit(Stmt):
    """break or continue; i: the counter of the enclosing while, which a continue would skip."""
    def __init__(self, kind, i=None): self.kind, self.i = kind, i

    def render(self, ind):
        inc = [ind + "%s = %s + 1;" % (self.i, self.i)] if self.i and self.kind == "continue" else []
        return inc + [ind + self.kind + ";"]


class DeferBlock(Stmt):
    def __init__(self, a, body): self.a, self.body = a, body
    def children(self): return [self.body]

    def render(self, ind):
        out = [ind + "{", ind + "    defer arena_reset(&mut %s);" % self.a]
        for s in self.body:
            out += s.render(ind + "    ")
        out.append(ind + "}")
        return out


HELPERS = {
    "fz_alloc": "fn fz_alloc(a: *mut Arena) -> MutBytes {\n    return arena_bytes(a, 16);\n}",
    "fz_alloc2": "fn fz_alloc2(a: *mut Arena) -> MutBytes {\n    return fz_alloc(a);\n}",
    "fz_alloc3": "fn fz_alloc3(a: *mut Arena) -> MutBytes {\n    let p: MutBytes = fz_alloc2(a);\n    return p;\n}",
    "fz_fresh": "fn fz_fresh(a: *mut Arena, c: bool) -> MutBytes {\n    if c {\n        arena_reset(a);\n    }\n    return arena_bytes(a, 16);\n}",
    "fz_reset_if": "fn fz_reset_if(a: *mut Arena, c: bool) {\n    if c {\n        arena_reset(a);\n    }\n}",
    "fz_str": 'fn fz_str(a: *mut Arena, x: string) -> string {\n    return str_concat(a, x, "+");\n}',
    "fz_boxed": "fn fz_boxed(p: *mut FzBox) -> *mut FzBox {\n    return p;\n}",
    "fz_box": "fn fz_box(a: *mut Arena, c: u8) -> *mut FzBox {\n    let p: *mut FzBox = arena_new<FzBox>(a);\n    p.b[0] = c;\n    p.b[1] = c;\n    return p;\n}",
    "fz_first": "fn fz_first(h: *FzHolder) -> u8 {\n    return bytes_get(h.p, 0);\n}",
    "fz_len": "fn fz_len(s: string) -> usize {\n    return s.len;\n}",
    "fz_view": "fn fz_view(s: string) -> string {\n    return s[0..1];\n}",
    "fz_total": "fn fz_total(ws: []string) -> usize {\n    let mut n: usize = 0;\n    let mut i: usize = 0;\n"
                "    while i < ws.len {\n        n = n + ws[i].len;\n        i = i + 1;\n    }\n    return n;\n}",
    "fz_firsts": "fn fz_firsts(ws: [2]string) -> string {\n    return ws[0];\n}",
    "fz_ptrs": "fn fz_ptrs(p: *[2]string) -> usize {\n    return p[1].len;\n}",
    "fz_pick": "fn fz_pick(a: *mut Arena, b: *mut Arena, c: bool) -> MutBytes {\n    if c {\n        return arena_bytes(a, 16);\n    }\n    return arena_bytes(b, 16);\n}",
    "fz_bump": "fn fz_bump(p: &mut i32) {\n    *p = *p + 1;\n}",
}
HELPERS.update({
    "fz_same": "fn fz_same(h: *mut FzHolder) -> *mut FzHolder {\n    return h;\n}",
    "fz_keep_p": "fn fz_keep_p(h: *mut FzHolder, v: MutBytes) {\n    h.p = v;\n}",
    "fz_keep_s": "fn fz_keep_s(h: *mut FzHolder, v: string) {\n    h.s = v;\n}",
    "fz_fill": 'fn fz_fill(h: *mut FzHolder, a: *mut Arena) {\n    h.s = str_concat(a, "f", "l");\n}',
    "fz_fill_lit": 'fn fz_fill_lit(h: *mut FzHolder, a: *mut Arena) {\n    let t: string = str_concat(a, "f", "l");\n    *h = FzHolder { p: h.p, s: t };\n}',
    "fz_fill_keep": 'fn fz_fill_keep(h: *mut FzHolder, a: *mut Arena) {\n    let q: *mut FzHolder = h;\n    fz_keep_s(q, str_concat(a, "f", "l"));\n}',
    "fz_say": 'fn fz_say(k: *mut FzCtx) -> string {\n    return str_concat(k.a, "s", "y");\n}',
})
HELPER_DEPS = {"fz_box": ["fz_boxed"], "fz_fill_keep": ["fz_keep_s"], "fz_alloc2": ["fz_alloc"], "fz_alloc3": ["fz_alloc2", "fz_alloc"]}


def walk(stmts):
    for s in stmts:
        yield s
        for block in s.children():
            yield from walk(block)


def render(body):
    """The whole program: imports, the helpers and struct it uses, then main."""
    used = set()
    holder = False
    for s in walk(body):
        for name in (getattr(s, "via", None), "fz_reset_if" if isinstance(s, Reset) and s.cond else None):
            if isinstance(s, LetView) and name is None:
                used.add("fz_view")
            if isinstance(s, UseArr) and name == s.via:
                used.add(name)
                continue
            if name:
                used.add(name)
                used.update(HELPER_DEPS.get(name, []))
        if isinstance(s, LetPick):
            used.add("fz_pick")
        if isinstance(s, MutLocal):
            used.add("fz_bump")
        if isinstance(s, LetHolder):
            holder = True
    out = ['import "std/mem.oc";', 'import "std/str.oc";', ""]
    if "fz_say" in used or any(isinstance(s, LetCtx) for s in walk(body)):
        out += ["struct FzCtx {", "    a: *mut Arena,", "    n: i32,", "}", ""]
    if "fz_box" in used:
        out += ["struct FzBox {", "    b: [8]u8,", "}", ""]
    if holder or "fz_first" in used:
        out += ["struct FzHolder {", "    p: MutBytes,", "    s: string,", "}", ""]
    for name in HELPERS:                       # fixed order: dependencies come first
        if name in used:
            out += [HELPERS[name], ""]
    out.append("fn main() {")
    if any(isinstance(s, LetSplit) or (isinstance(s, UseArr) and s.via == "str_join_slice") for s in walk(body)):
        out.append("    let mut fzj: Arena = arena_init(65536); // never reset: holds only slices and joins")
    for s in body:
        out += s.render("    ")
    out.append("}")
    return "\n".join(out) + "\n"


# ---------------------------------------------------------------------------------------
# Ground truth: run the statement tree abstractly.
# A state is (arenas, cells, unsafe, out): arenas maps a name to [epoch, dead], cells maps a
# cell ("p0", "h0.p", "r0[1]", ...) to (arena, epoch at allocation, content).
# ---------------------------------------------------------------------------------------

class State:
    def __init__(self):
        self.arenas, self.locals, self.cells, self.conds, self.unsafe, self.out = {}, {}, {}, {}, False, []
        self.exit = None           # "break" or "continue" on the way to the end of its loop

    def copy(self):
        s = State()
        s.arenas = {k: list(v) for k, v in self.arenas.items()}
        s.locals = {k: list(v) for k, v in self.locals.items()}
        s.cells, s.conds, s.unsafe, s.out = dict(self.cells), self.conds, self.unsafe, list(self.out)
        s.exit = self.exit
        return s

    def key(self):
        return (
            tuple(sorted((k, tuple(v)) for k, v in self.arenas.items())),
            tuple(sorted((k, tuple(v)) for k, v in self.locals.items())),
            tuple(sorted(self.cells.items())),
            self.unsafe,
            self.exit,
        )

    def static_key(self):
        cell_states = []
        for k, (a, epoch, _) in sorted(self.cells.items()):
            if a.startswith("@"):
                alive = self.locals[a[1:]][0] == epoch
            else:
                alive = (not self.arenas[a][1]) and (self.arenas[a][0] == epoch)
            cell_states.append((k, a, alive))
        return (
            tuple(sorted((k, v[1]) for k, v in self.arenas.items())),
            tuple(cell_states),
            self.unsafe,
            self.exit,
        )

    def use(self, cell):
        a, epoch, content = self.cells[norm(cell)]
        if a.startswith("@"):
            lepoch, lval = self.locals[a[1:]]
            if lepoch != epoch:
                self.unsafe = True
            return lval
        if self.arenas[a][0] != epoch or self.arenas[a][1]:
            self.unsafe = True
        return content

    def emit(self, text):
        if not self.unsafe:            # after a dangling use the real run has faulted
            self.out.append(text)

    def fresh(self, cell, a, content):
        self.cells[cell] = (a, self.arenas[a][0], content)

    def reset(self, a):
        self.arenas[a][0] += 1


def step(s, st, static, trace):
    """Apply one statement to state st; returns the list of resulting states."""
    if isinstance(s, NewArena):
        st.arenas[s.a] = [0, False]
    elif isinstance(s, LetCond):
        st.conds = dict(st.conds)
        st.conds[s.c] = s.value
    elif isinstance(s, LetPtr):            # Realloc too
        if s.via == "fz_fresh":
            if static:
                other = st.copy()
                other.reset(s.a)
                other.fresh(s.v, s.a, s.k)
                st.fresh(s.v, s.a, s.k)
                return [st, other]
            if st.conds[s.cond]:
                st.reset(s.a)
        st.fresh(s.v, s.a, s.k)
    elif isinstance(s, LetStr):
        text = s.lit
        if s.via == "fz_box":
            text = s.lit[0] * 2
        elif s.via == "fz_str":
            text = (st.use(s.src) if s.src else s.lit) + "+"
        else:
            text += st.use(s.src) if s.src else s.lit[::-1]
        st.fresh(s.v, s.a, text)
    elif isinstance(s, LetHolder):
        st.use(s.p)
        st.use(s.s)
        st.cells[s.h + ".p"] = st.cells[s.p]
        st.cells[s.h + ".s"] = st.cells[s.s]
    elif isinstance(s, LetArr):
        for i, c in enumerate(s.cells):
            st.use(c)
            st.cells["%s[%d]" % (s.r, i)] = st.cells[c]
    elif isinstance(s, LetView):
        a, epoch, content = st.cells[s.src]
        st.use(s.src)
        st.cells[s.v] = (a, epoch, content[:1])
    elif isinstance(s, LetSplit):
        a, epoch, content = st.cells[s.src]
        st.use(s.src)
        st.cells[s.t] = (a, epoch, str(content.count("a") + 1))
    elif isinstance(s, LetStrArr):
        for i, c in enumerate(s.cells):
            st.use(c)
            st.cells["%s[%d]" % (s.q, i)] = st.cells[c]
    elif isinstance(s, UseArr):
        a = st.use(s.q + "[0]")
        b = st.use(s.q + "[1]")
        if trace is not None and not static:
            trace[id(s)] = st.cells[s.q + "[0]"][0]
        if s.via == "fz_total":
            st.emit(str(len(a) + len(b)))
        elif s.via == "str_join_slice":
            st.emit(a + "-" + b)
        elif s.via == "fz_firsts":
            st.emit(a)
        else:
            st.emit(str(len(b)))
    elif isinstance(s, Reset):
        if s.cond and static:
            other = st.copy()
            other.reset(s.a)
            return [st, other]
        if not s.cond or st.conds[s.cond]:
            st.reset(s.a)
    elif isinstance(s, Deinit):
        st.arenas[s.a][1] = True
    elif isinstance(s, Use):
        if trace is not None and not static:
            trace[id(s)] = st.cells[norm(s.cell)][0]
        content = st.use(s.cell)
        st.emit(str(len(content)) if s.via == "fz_len" else str(content))
    elif isinstance(s, Store):
        st.use(s.src)
        st.cells[norm(s.dst)] = st.cells[s.src]
    elif isinstance(s, LetHolderPtr):
        st.cells[s.h + ".p"]               # (a removed holder: the minimizer)
    elif isinstance(s, Keep):
        st.use(s.src)
        st.cells[s.h + ".p"]
        st.cells[s.h + "." + s.field] = st.cells[s.src]
    elif isinstance(s, Fill):
        if s.via == "fz_fill_lit":
            st.use(s.h + ".p")
        st.cells[s.h + ".p"]
        st.fresh(s.h + ".s", s.a, "fl")
    elif isinstance(s, LetCtx):
        st.arenas[s.a]
    elif isinstance(s, Say):
        st.cells[s.v]
        st.fresh(s.v, s.a, "sy")
    elif isinstance(s, CopyVar):
        st.use(s.src)
        st.cells[s.dst] = st.cells[s.src]
    elif isinstance(s, LetPick):
        if static:
            other = st.copy()
            st.fresh(s.v, s.a, s.k)
            other.fresh(s.v, s.b, s.k)
            return [st, other]
        st.fresh(s.v, s.a if st.conds[s.cond] else s.b, s.k)
    elif isinstance(s, LetLocal):
        st.locals[s.x] = [0, s.val]
    elif isinstance(s, (LetRef, RebindRef)):
        st.cells[s.r] = ("@" + s.x, st.locals[s.x][0], None)
    elif isinstance(s, MutLocal):
        st.locals[s.x][0] += 1
        st.locals[s.x][1] += 1
    elif isinstance(s, UseRef):
        if trace is not None and not static:
            trace[id(s)] = st.cells[s.r][0]
        st.emit(str(st.use(s.r)))
    elif isinstance(s, If):
        if static:
            other = st.copy()
            return run(s.then, [st], static, trace) + run(s.els, [other], static, trace)
        return run(s.then if st.conds[s.c] else s.els, [st], static, trace)
    elif isinstance(s, (While, ForRange)):
        if static:
            out = [st.copy()]
            seen = {st.static_key()}
            frontier = [st]
            while frontier:
                nxt = run(s.body, frontier, static, trace)
                new_frontier = []
                for c in nxt:
                    if c.exit == "break":      # leaves the loop; run() merges equal states
                        c.exit = None
                        out.append(c)
                        continue
                    c.exit = None
                    k = c.static_key()
                    if k not in seen:
                        seen.add(k)
                        out.append(c.copy())
                        new_frontier.append(c)
                frontier = new_frontier
            return out
        cur = [st]
        for _ in range(s.n):
            cur = run(s.body, cur, static, trace)
            left, cur[0].exit = cur[0].exit == "break", None
            if left:
                break
        return cur
    elif isinstance(s, Exit):
        st.exit = s.kind
    elif isinstance(s, DeferBlock):
        after = run(s.body, [st], static, trace)
        for c in after:
            c.reset(s.a)
        return after
    return [st]


def run(stmts, states, static, trace=None):
    for s in stmts:
        nxt, seen = [], set()
        for st in states:
            for r in [st] if st.exit else step(s, st, static, trace):
                k = r.static_key() if static else r.key()
                if not static or k not in seen:
                    seen.add(k)
                    nxt.append(r)
        states = nxt
    return states


def label(body, trace=None):
    """(label, expected stdout lines of the real run)."""
    dyn = run(body, [State()], False, trace)[0]
    if dyn.exit:
        raise KeyError("an exit outside a loop")   # only the minimizer makes one
    if dyn.unsafe:
        return UNSAFE, dyn.out
    if any(st.unsafe for st in run(body, [State()], True)):
        return PATH_UNSAFE, dyn.out
    return SAFE, dyn.out


# ---------------------------------------------------------------------------------------
# Generation. phase "A": straight line, one or two arenas; "B": also helpers, structs and
# arrays; "C": also if / while and conditional resets in callees.
# ---------------------------------------------------------------------------------------

WORDS = ["ab", "cd", "oc", "xy", "hi", "zz"]


class Gen:
    def __init__(self, rng, phase):
        self.rng, self.phase = rng, phase
        self.n = {}
        self.arena_of = {}        # ptr/str variable -> its arena (or tuple of arenas for LetPick)
        self.valid = {}           # cell -> kind, for cells believed usable here (a guide only)
        self.ptr_vars, self.str_vars, self.holders, self.arrays, self.conds = [], [], [], [], []
        self.str_arrays = []
        self.local_vars, self.ref_vars = [], []
        self.ref_target = {}      # ref var -> local var name
        self.pointed = set()      # holders with a pointer to them, h0 -> h0q
        self.ctxs = []            # (context variable, its arena)
        self.loops = []           # enclosing loops: (counter of a while or None, self.valid at each exit)

    def name(self, prefix):
        k = self.n.get(prefix, 0)
        self.n[prefix] = k + 1
        return "%s%d" % (prefix, k)

    def program(self):
        r = self.rng
        body = []
        self.arenas = [self.name("a") for _ in range(r.randint(1, 2 if self.phase == "A" else 3))]
        body += [NewArena(a) for a in self.arenas]
        if self.phase == "C":
            for _ in range(r.randint(1, 2)):
                c = self.name("c")
                self.conds.append(c)
                body.append(LetCond(c, r.random() < 0.5))
        if self.phase != "A":
            for _ in range(r.randint(1, 2)):
                x = self.name("lx")
                self.local_vars.append(x)
                body.append(LetLocal(x, r.randint(1, 50)))
            for _ in range(r.randint(1, 2)):
                rf = self.name("rf")
                x = r.choice(self.local_vars)
                self.ref_vars.append(rf)
                self.ref_target[rf] = x
                self.valid[rf] = "ref"
                body.append(LetRef(rf, x))
        for _ in range(r.randint(3, 6)):
            body.append(self.new_ptr())
        if self.phase != "A" and r.random() < 0.6:   # a holder, mostly with a pointer to it, and a context
            body.append(self.new_str())
            made = [self.gen_holder(0)]
            made += [self.gen_holderptr(0) if r.random() < 0.7 else None, self.gen_ctx(0) if r.random() < 0.5 else None]
            body += [s for s in made if s is not None]
        body += self.block(r.randint(4, 12), top=True)
        for cell, kind in sorted(self.valid.items()):
            if r.random() < 0.5:
                if kind == "ref":
                    body.append(UseRef(cell))
                else:
                    body.append(Use(cell, kind))
        body += [Deinit(a) for a in self.arenas]
        return body

    def new_ptr(self):
        r = self.rng
        v, a = self.name("p"), r.choice(self.arenas)
        via, cond = None, None
        if self.phase != "A" and r.random() < 0.4:
            via = r.choice(["fz_alloc", "fz_alloc2", "fz_alloc3"] + (["fz_fresh"] if self.conds else []))
            if via == "fz_fresh":
                cond = r.choice(self.conds)
                self.drop_arena(a)
        self.arena_of[v] = a
        self.ptr_vars.append(v)
        self.valid[v] = "ptr"
        return LetPtr(v, a, r.randint(1, 250), via, cond)

    def new_str(self):
        r = self.rng
        v, a = self.name("s"), r.choice(self.arenas)
        strs = [c for c, k in self.valid.items() if k == "str" and "." not in c]
        src = r.choice(strs) if strs and r.random() < 0.5 else None
        via = r.choice(["fz_str", "fz_box"]) if self.phase != "A" and r.random() < 0.4 else None
        self.arena_of[v] = a
        self.str_vars.append(v)
        self.valid[v] = "str"
        return LetStr(v, a, r.choice(WORDS), src, via)

    def drop_arena(self, a):
        for cell in list(self.valid):
            ca = self.cell_arena(cell)
            if ca == a or (isinstance(ca, tuple) and a in ca):
                del self.valid[cell]

    def drop_local(self, x):
        for rf in list(self.valid):
            if self.valid[rf] == "ref" and self.ref_target.get(rf) == x:
                del self.valid[rf]

    def cell_arena(self, cell):
        return self.arena_of.get(cell)

    def pick_cell(self, kind=None):
        r = self.rng
        cells = [c for c, k in self.valid.items() if k != "ref" and kind in (None, k)]
        if r.random() < 0.06 or not cells:   # now and then a cell that may be dangling
            cells = [c for c in self.all_cells() if kind in (None, self.kind_of(c))]
        return r.choice(cells) if cells else None

    def all_cells(self):
        out = list(self.arena_of)
        for h in self.holders:
            out += [h + ".p", h + ".s"]
        for a in self.arrays + self.str_arrays:
            out += [a + "[0]", a + "[1]"]
        return out

    def kind_of(self, cell):
        if cell.startswith("t"):
            return "parts"
        if cell.endswith(".s") or cell.startswith("s") or cell.startswith("q"):
            return "str"
        return "ptr"

    def block(self, steps, top=False, depth=0):
        r = self.rng
        out = []
        for _ in range(steps):
            choices = ["use", "use", "reset", "realloc"]
            if top:
                choices += ["ptr", "str"]
                if self.phase != "A":
                    choices += ["holder", "holder", "array", "strarray", "strarray", "str", "view", "view", "split",
                                "holderptr", "ctx"]
                    if self.phase == "C" and len(self.arenas) >= 2 and self.conds:
                        choices += ["pick"]
            if self.phase != "A":
                choices += ["store", "copyvar", "rebindref", "mutlocal", "useref"]
                choices += ["keep", "keep", "fill", "fill", "store", "use"] if self.holders else []
                choices += ["say"] if self.ctxs else []
            if self.phase == "C" and depth < 2:
                choices += ["if", "while", "forrange", "deferblock"]
            if self.loops:
                choices += ["exit"]
            what = r.choice(choices)
            s = getattr(self, "gen_" + what)(depth)
            if s is not None:
                out.append(s)
        return out

    def spell(self, cell):
        """cell, through the pointer to its holder now and then."""
        h = cell.split(".")[0]
        return cell.replace(".", "q.") if h in self.pointed and self.rng.random() < 0.6 else cell

    def holder_ref(self, h):
        return h + "q" if h in self.pointed else "&mut " + h     # &mut would end h0q's borrow

    def gen_holderptr(self, depth):
        free = [h for h in self.holders if h not in self.pointed]
        if not free:
            return None
        h = self.rng.choice(free)
        self.pointed.add(h)
        return LetHolderPtr(h, "fz_same" if self.rng.random() < 0.3 else None)

    def gen_keep(self, depth):
        field = self.rng.choice("ps")
        src = self.pick_cell("ptr" if field == "p" else "str")
        if not self.holders or src is None or "." in src or "[" in src:
            return None
        h = self.rng.choice(self.holders)
        cell = h + "." + field
        self.arena_of[cell] = self.arena_of[src]
        if src in self.valid:
            self.valid[cell] = self.kind_of(cell)
        else:
            self.valid.pop(cell, None)
        return Keep(h, field, src, self.holder_ref(h))

    def gen_fill(self, depth):
        if not self.holders:
            return None
        h, a = self.rng.choice(self.holders), self.rng.choice(self.arenas)
        via = self.rng.choice(["fz_fill", "fz_fill_lit", "fz_fill_keep"])
        if via == "fz_fill_lit" and h + ".p" not in self.valid:
            via = "fz_fill"
        self.arena_of[h + ".s"], self.valid[h + ".s"] = a, "str"
        return Fill(h, a, self.holder_ref(h), via)

    def gen_ctx(self, depth):
        self.ctxs.append((self.name("k"), self.rng.choice(self.arenas)))
        return LetCtx(*self.ctxs[-1])

    def gen_say(self, depth):
        if not self.ctxs or not self.str_vars:
            return None
        (k, a), v = self.rng.choice(self.ctxs), self.rng.choice(self.str_vars)
        self.arena_of[v], self.valid[v] = a, "str"
        return Say(v, k, a)

    def gen_ptr(self, depth): return self.new_ptr()
    def gen_str(self, depth): return self.new_str()

    def gen_pick(self, depth):
        if len(self.arenas) < 2 or not self.conds:
            return None
        a, b = self.rng.sample(self.arenas, 2)
        v = self.name("p")
        self.arena_of[v] = (a, b)
        self.ptr_vars.append(v)
        self.valid[v] = "ptr"
        return LetPick(v, a, b, self.rng.choice(self.conds), self.rng.randint(1, 250))

    def gen_copyvar(self, depth):
        r = self.rng
        groups = []
        if len(self.ptr_vars) >= 2:
            groups.append(("ptr", self.ptr_vars))
        if len(self.str_vars) >= 2:
            groups.append(("str", self.str_vars))
        if not groups:
            return None
        kind, pool = r.choice(groups)
        dst = r.choice(pool)
        srcs = [v for v in pool if v != dst]
        src = r.choice(srcs)
        self.arena_of[dst] = self.arena_of[src]
        if src in self.valid:
            self.valid[dst] = kind
        else:
            self.valid.pop(dst, None)
        return CopyVar(dst, src)

    def gen_rebindref(self, depth):
        if not self.ref_vars or not self.local_vars:
            return None
        rf = self.rng.choice(self.ref_vars)
        x = self.rng.choice(self.local_vars)
        self.ref_target[rf] = x
        self.valid[rf] = "ref"
        return RebindRef(rf, x)

    def gen_mutlocal(self, depth):
        if not self.local_vars:
            return None
        x = self.rng.choice(self.local_vars)
        self.drop_local(x)
        return MutLocal(x)

    def gen_useref(self, depth):
        if not self.ref_vars:
            return None
        usable = [rf for rf in self.ref_vars if rf in self.valid]
        if usable and self.rng.random() >= 0.15:
            rf = self.rng.choice(usable)
        else:
            rf = self.rng.choice(self.ref_vars)
        return UseRef(rf)

    def gen_view(self, depth):
        src = self.pick_cell("str")
        if src is None or "." in src or "[" in src:
            return None
        v = self.name("s")
        self.arena_of[v] = self.arena_of[src]
        self.str_vars.append(v)
        if src in self.valid:
            self.valid[v] = "str"
        return LetView(v, src)

    def gen_split(self, depth):
        src = self.pick_cell("str")
        if src is None or "." in src or "[" in src:
            return None
        t = self.name("t")
        self.arena_of[t] = self.arena_of[src]
        if src in self.valid:
            self.valid[t] = "parts"
        return LetSplit(t, src)

    def gen_strarray(self, depth):
        a, b = self.pick_cell("str"), self.pick_cell("str")
        if a is None or b is None or "." in a + b or "[" in a + b:
            return None
        q = self.name("q")
        self.str_arrays.append(q)
        self.arena_of[q + "[0]"], self.arena_of[q + "[1]"] = self.arena_of[a], self.arena_of[b]
        self.valid[q + "[0]"], self.valid[q + "[1]"] = "str", "str"
        return LetStrArr(q, [a, b])

    def gen_use(self, depth):
        if self.str_arrays and self.rng.random() < 0.25:
            q = self.rng.choice(self.str_arrays)
            return UseArr(q, self.rng.choice(["fz_total", "fz_firsts", "fz_ptrs", "str_join_slice"]))
        cell = self.pick_cell()
        if cell is None:
            return None
        kind = self.kind_of(cell)
        via = None
        if self.phase != "A":
            if kind == "str" and self.rng.random() < 0.3:
                via = "fz_len"
            elif cell.endswith(".p") and self.rng.random() < 0.4:
                return Use(cell, kind, "fz_first")
        return Use(self.spell(cell), kind, via)

    def gen_reset(self, depth):
        a = self.rng.choice(self.arenas)
        cond = self.rng.choice(self.conds) if self.conds and self.rng.random() < 0.4 else None
        self.drop_arena(a)
        return Reset(a, cond)

    def gen_realloc(self, depth):
        if not self.ptr_vars:
            return None
        v = self.rng.choice(self.ptr_vars)
        a = self.arena_of[v]
        if isinstance(a, tuple) or (len(self.arenas) > 1 and self.rng.random() < 0.5):
            a = self.rng.choice(self.arenas)
            self.arena_of[v] = a
        self.valid[v] = "ptr"
        return Realloc(v, a, self.rng.randint(1, 250))

    def gen_holder(self, depth):
        p, s = self.pick_cell("ptr"), self.pick_cell("str")
        if p is None or s is None or "." in p or "[" in p or "." in s:
            return None
        h = self.name("h")
        self.holders.append(h)
        self.arena_of[h + ".p"], self.arena_of[h + ".s"] = self.arena_of.get(p), self.arena_of.get(s)
        self.valid[h + ".p"], self.valid[h + ".s"] = "ptr", "str"
        return LetHolder(h, p, s)

    def gen_array(self, depth):
        a, b = self.pick_cell("ptr"), self.pick_cell("ptr")
        if a is None or b is None or "." in a + b or "[" in a + b:
            return None
        rr = self.name("r")
        self.arrays.append(rr)
        self.arena_of[rr + "[0]"], self.arena_of[rr + "[1]"] = self.arena_of[a], self.arena_of[b]
        self.valid[rr + "[0]"], self.valid[rr + "[1]"] = "ptr", "ptr"
        return LetArr(rr, [a, b])

    def gen_store(self, depth):
        dsts = [h + ".p" for h in self.holders] + [h + ".s" for h in self.holders] + \
               ["%s[%d]" % (a, i) for a in self.arrays + self.str_arrays for i in (0, 1)]
        if not dsts:
            return None
        dst = self.rng.choice(dsts)
        src = self.pick_cell(self.kind_of(dst))
        if src is None or "." in src or "[" in src:
            return None
        self.arena_of[dst] = self.arena_of[src]
        if src in self.valid:
            self.valid[dst] = self.kind_of(dst)
        else:
            self.valid.pop(dst, None)
        return Store(self.spell(dst), src)

    def gen_if(self, depth):
        if not self.conds:
            return None
        before = dict(self.valid)
        then = self.block(self.rng.randint(1, 3), depth=depth + 1)
        after_then = self.valid
        self.valid = dict(before)
        els = self.block(self.rng.randint(0, 2), depth=depth + 1)
        self.valid = {c: k for c, k in self.valid.items() if c in after_then}
        return If(self.rng.choice(self.conds), then, els)

    def gen_while(self, depth):
        i = self.name("i")
        return While(i, self.rng.randint(1, 5), self.loop_body(i, self.rng.randint(1, 4), depth))

    def gen_forrange(self, depth):
        return ForRange(self.name("fi"), self.rng.randint(1, 4), self.loop_body(None, self.rng.randint(1, 3), depth))

    def loop_body(self, counter, steps, depth):
        exits = [dict(self.valid)]
        self.loops.append((counter, exits))
        body = self.block(steps, depth=depth + 1)
        self.loops.pop()
        self.valid = {c: k for c, k in self.valid.items() if all(c in e for e in exits)}
        return body

    def gen_exit(self, depth):
        """if c { [one statement;] break; } or continue"""
        if not self.conds:
            return None
        counter, exits = self.loops[-1]
        before = dict(self.valid)
        then = self.block(self.rng.randint(0, 1), depth=2)
        if self.rng.random() < 0.3:
            then.append(self.gen_reset(depth))
        if self.rng.random() < 0.7:          # else what follows the loop may use what this exit left stale
            exits.append(self.valid)
        self.valid = before
        return If(self.rng.choice(self.conds), then + [Exit(self.rng.choice(["break", "continue"]), counter)], [])

    def gen_deferblock(self, depth):
        a = self.rng.choice(self.arenas)
        body = self.block(self.rng.randint(1, 3), depth=depth + 1)
        self.drop_arena(a)
        return DeferBlock(a, body)


def find_uses(body, trace):
    """(block, index) of every Use that the real run executes."""
    out = []

    def visit(block):
        for i, s in enumerate(block):
            if isinstance(s, (Use, UseArr, UseRef)) and id(s) in trace:
                out.append((block, i))
            for b in s.children():
                visit(b)
    visit(body)
    return out


def generate(seed, phase):
    """(body, label, expected stdout) for this seed. Half the SAFE programs get a reset or
    deinit inserted just before a use that runs, which makes them UNSAFE."""
    rng = random.Random(seed)
    body = Gen(rng, phase).program()
    trace = {}
    lab, out = label(body, trace)
    if lab == SAFE and rng.random() < 0.5:
        uses = find_uses(body, trace)
        if uses:
            held = [(b, j) for b, j in uses if isinstance(b[j], Use) and b[j].cell.startswith("h")]
            block, i = rng.choice(held if held and rng.random() < 0.7 else uses)
            a = trace[id(block[i])]
            if a.startswith("@"):
                block.insert(i, MutLocal(a[1:]))
            else:
                block.insert(i, Deinit(a) if rng.random() < 0.2 else Reset(a))
            lab, out = label(body)
    return body, lab, out
