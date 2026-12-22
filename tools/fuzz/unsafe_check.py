"""Random `unsafe`-block programs (#172), with their ground truth.

Each program declares 0-2 `unsafe fn` helpers and builds a `main()` from safe and gated
operations placed at lexical depth 0, inside `unsafe { ... }` blocks, inside nested `unsafe`
blocks, inside `if` branches, right after a closing `}` of an `unsafe` block, and inside
`unsafe fn` bodies (which are NOT implicitly unsafe).

Ground truth:
  REJECT  at least one gated operation (raw pointer indexing incl. null raw indexing, pointer
          arithmetic, integer-to-pointer cast other than literal `0`, pointee-type cast,
          const-to-mut cast, `extern fn` call, or `unsafe fn` call) appears at unsafe_depth == 0.
  ACCEPT  every gated operation is lexically inside an `unsafe { ... }` block. Then the program
          must compile cleanly and exit 0 on both C and native backends.
"""

import random

ACCEPT, REJECT = "accept", "reject"

PRELUDE = '''import "std/mem.oc";
extern fn sys_host_target() -> i32;
struct FzPair { a: i32, b: i32 }
'''

GATED_MAIN = [
    "let _ = p[0];",
    "if false { let _ = (0).as(*mut u8)[0]; }",
    "let _ = (p + 1).as(usize);",
    "let _ = (p - 0).as(usize);",
    "let _ = (64).as(*u8).as(usize);",
    "let _ = z.as(*u8).as(usize);",
    "let _ = (1 - 1).as(*u8).as(usize);",
    "let _ = (&arr).as(*u8).as(usize);",
    "let _ = pc.as(*mut i32).as(usize);",
    "let _ = sys_host_target();",
    "let _ = arena_alloc(&mut a, 8).as(usize);",
    "let _ = MutBytes { ptr: (0).as(*mut u8), len: 0 };",
    "let _ = string { ptr: s.ptr, len: 1 };",
    "if false { let mut mb: MutBytes = bytes_empty(); mb.len = 0; }",
]

GATED_HELPER = [
    "let _ = p[0];",
    "if false { let _ = (0).as(*mut u8)[0]; }",
    "let _ = (p + 1).as(usize);",
    "let _ = (64).as(*u8).as(usize);",
    "let _ = (1 - 1).as(*u8).as(usize);",
    "let _ = p.as(*mut u8).as(usize);",
    "let _ = p.as(*i32).as(usize);",
    "let _ = sys_host_target();",
]

SAFE_MAIN = [
    "let _ = (0).as(*mut u8).as(usize);",
    "let _ = (0).as(*FzPair).as(usize);",
    "let _ = p.as(usize);",
    "let _ = pm.as(*i32).as(usize);",
    "let _ = *pc + pp.a;",
    "let _ = pa[1];",
    "let _ = s[0];",
]

SAFE_HELPER = [
    "let _ = (0).as(*u8).as(usize);",
    "let _ = p.as(usize);",
    "let _ = *p;",
]


class Episode:
    def __init__(self, lines, bad):
        self.lines = list(lines)
        self.bad = bad


class Program:
    def __init__(self, helpers, episodes):
        self.helpers = helpers      # list of (name, lines, bad)
        self.episodes = episodes    # list of Episode


class Gen:
    def __init__(self, rng):
        self.rng = rng

    def op(self, pool_safe, pool_gated, allow_gated):
        if allow_gated and self.rng.random() < 0.7:
            return self.rng.choice(pool_gated), True
        return self.rng.choice(pool_safe), False

    def make_helper(self, idx, allow_bad):
        name = "fz_u%d" % idx
        lines = []
        bad = False
        for _ in range(self.rng.randrange(1, 3)):
            wrapped = self.rng.random() < (0.45 if allow_bad else 1.0)
            if wrapped:
                stmt, _ = self.op(SAFE_HELPER, GATED_HELPER, True)
                lines += ["    unsafe {", "        " + stmt, "    }"]
            else:
                stmt, is_gated = self.op(SAFE_HELPER, GATED_HELPER, allow_bad)
                lines.append("    " + stmt)
                if is_gated:
                    bad = True
        return name, lines, bad

    def make_episode(self, helper_names, allow_bad):
        rng = self.rng
        kind = rng.choice(["bare", "unsafe_block", "nested_after", "if_wrap", "loop_exit", "call_helper"])
        if kind == "call_helper" and not helper_names:
            kind = "bare"

        if kind == "bare":
            stmt, is_gated = self.op(SAFE_MAIN, GATED_MAIN, allow_bad)
            return Episode([stmt], is_gated)

        if kind == "unsafe_block":
            inner = []
            for _ in range(rng.randrange(1, 4)):
                if helper_names and rng.random() < 0.25:
                    inner.append("    %s(p);" % rng.choice(helper_names))
                else:
                    stmt, _ = self.op(SAFE_MAIN, GATED_MAIN, True)
                    inner.append("    " + stmt)
            return Episode(["unsafe {"] + inner + ["}"], False)

        if kind == "nested_after":
            s1, _ = self.op(SAFE_MAIN, GATED_MAIN, True)
            s2, _ = self.op(SAFE_MAIN, GATED_MAIN, True)
            post, post_gated = self.op(SAFE_MAIN, GATED_MAIN, allow_bad)
            lines = [
                "unsafe {",
                "    " + s1,
                "    unsafe {",
                "        " + s2,
                "    }",
                "}",
                post,
            ]
            return Episode(lines, post_gated)

        if kind == "if_wrap":
            in_unsafe = rng.random() < (0.5 if allow_bad else 1.0)
            cond = rng.choice(["true", "false"])
            if in_unsafe:
                stmt, _ = self.op(SAFE_MAIN, GATED_MAIN, True)
                return Episode(["unsafe {", "    if %s {" % cond, "        " + stmt, "    }", "}"], False)
            stmt, is_gated = self.op(SAFE_MAIN, GATED_MAIN, allow_bad)
            return Episode(["if %s {" % cond, "    " + stmt, "}"], is_gated)

        if kind == "loop_exit":     # the block ends at its brace, not where a path leaves it
            s1, _ = self.op(SAFE_MAIN, GATED_MAIN, True)
            s2, _ = self.op(SAFE_MAIN, GATED_MAIN, True)
            rest, rest_gated = self.op(SAFE_MAIN, GATED_MAIN, allow_bad)
            post, post_gated = self.op(SAFE_MAIN, GATED_MAIN, allow_bad)
            leave = "if %s { %s; }" % (rng.choice(["true", "false"]), rng.choice(["break", "continue"]))
            return Episode(["for _k in 0..2 {", "    unsafe {", "        " + s1, "        " + leave, "        " + s2,
                            "    }", "    " + rest, "}", post], rest_gated or post_gated)

        # call_helper
        h = rng.choice(helper_names)
        if allow_bad and rng.random() < 0.6:
            return Episode(["%s(p);" % h], True)
        return Episode(["unsafe { %s(p); }" % h], False)

    def program(self):
        want_reject = self.rng.random() < 0.5
        n_helpers = self.rng.randrange(0, 3)
        helpers = [self.make_helper(i, allow_bad=want_reject) for i in range(n_helpers)]
        names = [h[0] for h in helpers]
        episodes = [self.make_episode(names, allow_bad=want_reject)
                    for _ in range(self.rng.randrange(2, 6))]
        if want_reject and not (any(h[2] for h in helpers) or any(e.bad for e in episodes)):
            # Guarantee a rejected case when want_reject was chosen so acceptance stays ~50/50.
            stmt = self.rng.choice(GATED_MAIN)
            episodes.append(Episode([stmt], True))
        return Program(helpers, episodes)


def label(prog):
    bad = any(h[2] for h in prog.helpers) or any(e.bad for e in prog.episodes)
    return REJECT if bad else ACCEPT


def render(prog):
    out = [PRELUDE]
    for name, lines, _ in prog.helpers:
        out.append("unsafe fn %s(p: *u8) {" % name)
        out += lines
        out.append("}\n")
    out += [
        "fn main() {",
        "    let mut a: Arena = arena_init(4096);",
        '    let s: string = "abcd";',
        "    let p: *u8 = s.ptr;",
        "    let mut arr: [4]i32 = [1, 2, 3, 4];",
        "    let mut x: i32 = 5;",
        "    let pm: *mut i32 = &mut x;",
        "    let pc: *i32 = &x;",
        "    let pa: *[4]i32 = &arr;",
        "    let pr: FzPair = FzPair { a: 1, b: 2 };",
        "    let pp: *FzPair = &pr;",
        "    let z: usize = 0;",
    ]
    for e in prog.episodes:
        out += ["    " + l for l in e.lines]
    out += ["    arena_deinit(&mut a);", "}"]
    return "\n".join(out) + "\n"


def generate(seed):
    return Gen(random.Random(seed)).program()
