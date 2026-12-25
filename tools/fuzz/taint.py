"""Random taint-flow programs for the taint checker (#146 phase 4), with their ground truth.

Each episode makes a value, external input (env_get, arg_at) or a constant, passes it through a chain
of steps (a copy, a view, a concatenation, a struct field, an array element, an out parameter,
a helper that returns it, a store or read through a pointer or slice, a store by a helper
further behind the pointer it gets, a loop that break or continue may leave) and hands the result to a sink (system, sys_unlink, sys_open, or a
wrapper function around one), optionally inside `if is_safe_path(...)`.

Ground truth, from the model (docs/checkers.html, taint):
  TAINTED  some episode passes external input to a sink without the is_safe_path guard;
  SAFE     none does. Conditions are not evaluated: a value counts if some path carries it.
One step is a documented edge of the checker, reported as a known class, not a failure:
  clean_field   a clean field read from a struct that also holds input: safe, but the checker
                taints a struct as a whole (conservative) -> false-positive-struct-field.
Nothing is run: the programs would call system() with whatever the environment holds.
"""

import random

SAFE, TAINTED = "safe", "tainted"

PRELUDE = '''import "std/mem.oc";
import "std/os.oc";
import "std/str.oc";
extern fn system(cmd: *u8) -> i32;
extern fn sys_unlink(path: *u8) -> i32;
extern fn sys_open(path: *u8, flags: i32, mode: u32) -> i32;
extern fn sys_close(fd: i32) -> i32;
struct FzT { s: string, n: i32 }
struct FzT2 { bad: string, ok: string }
struct FzQ { p: *mut FzT }
struct FzL { s: string, next: *mut FzL }

fn is_safe_path(s: string, allow_backslash: bool) -> bool {
    return s.len > 0 && s.len < 64 && !allow_backslash;
}

fn fz_pass(s: string) -> string { return s; }

fn fz_put(o: *mut string, v: string) { *o = v; }

fn fz_set(h: *mut FzT, v: string) { h.s = v; }

fn fz_hold(q: *mut FzQ, h: *mut FzT) { q.p = h; }

fn fz_same(h: *mut FzT) -> *mut FzT { return h; }

fn fz_first(l: *mut FzL, v: string) { l.s = v; }

fn fz_last(l: *mut FzL) -> *mut FzL {
    let mut c: *mut FzL = l;
    while c.next != (0).as(*mut FzL) { c = c.next; }
    return c;
}

fn fz_next(l: *mut FzL, v: string) { l.next.s = v; }

fn fz_walk(l: *mut FzL, v: string) {
    let mut c = l;
    while c.next != (0).as(*mut FzL) { c = c.next; }
    c.s = v;
}

fn fz_end(l: *mut FzL, v: string) { let c = fz_last(l); c.s = v; }

fn fz_call(l: *mut FzL, v: string) { fz_first(l.next, v); }

fn fz_slot(l: *mut FzL, v: string) { fz_put(&mut l.next.s, v); }

fn fz_skip(p: *mut *mut FzL) { *p = (*p).next; }

fn fz_hop(l: *mut FzL, v: string) { let mut c: *mut FzL = l; fz_skip(&mut c); c.s = v; }

fn fz_deep(q: *FzQ, v: string) { q.p.s = v; }

fn fz_run(c: *u8) { unsafe { let _ = system(c); } }

fn fz_rm(p: *u8) { unsafe { let _ = sys_unlink(p); } }
'''

STEPS = ["copy", "view", "concat", "field", "array", "out", "pass", "clean_field", "alias", "pointer", "slice", "loop", "behind"]
SINKS = ["system", "unlink", "open", "run", "rm"]


class Episode:
    """model: the value reaching the sink is input; expect: what the documented rules let the
    checker see (they differ only after a clean_field step)."""
    def __init__(self, lines, model, expect, guarded):
        self.lines, self.model, self.expect, self.guarded = lines, model, expect, guarded


class Gen:
    def __init__(self, rng):
        self.rng = rng
        self.n = 0

    def name(self, prefix):
        self.n += 1
        return "%s%d" % (prefix, self.n)

    def episode(self):
        rng = self.rng
        tainted = rng.random() < 0.6
        v = self.name("v")
        self.arena = tainted and rng.random() < 0.5     # the value is in arena memory
        source = ('env_get(&mut a, "FZ_IN")' if self.arena else "arg_at(1)") if tainted else '"fz-file"'
        lines = ["let %s: string = %s;" % (v, source)]
        model = expect = tainted
        cur = v
        for _ in range(rng.randrange(0, 4)):
            step = rng.choices(STEPS, weights=[3, 3, 2, 2, 2, 2, 2, 1, 1, 4, 2, 3, 3])[0]
            w = self.name("w")
            if step == "copy":
                lines.append("let %s: string = %s;" % (w, cur))
            elif step == "view":
                lines.append("let %s: string = trim(%s);" % (w, cur))
            elif step == "concat":
                lines.append('let %s: string = str_concat(&mut a, %s, "x");' % (w, cur))
                self.arena = True
            elif step == "field":
                h = self.name("h")
                lines += ["let %s: FzT = FzT { s: %s, n: 1 };" % (h, cur), "let %s: string = %s.s;" % (w, h)]
            elif step == "array":
                r = self.name("r")
                lines += ['let mut %s: [2]string = ["", ""];' % r, "%s[1] = %s;" % (r, cur), "let %s: string = %s[1];" % (w, r)]
            elif step == "out":
                lines += ['let mut %s: string = "";' % w, "fz_put(&mut %s, %s);" % (w, cur)]
            elif step == "pass":
                lines.append("let %s: string = fz_pass(%s);" % (w, cur))
            elif step == "clean_field":
                h = self.name("h")
                lines += ['let %s: FzT2 = FzT2 { bad: %s, ok: "fz-file" };' % (h, cur), "let %s: string = %s.ok;" % (w, h)]
                model = False              # the field read is the constant
                # expect: unchanged, the struct is tainted as a whole
            elif step == "pointer":
                kept = self.pointer(lines, cur, w)
                model, expect = model and kept, expect and kept
            elif step == "slice":
                r, s = self.name("r"), self.name("s")
                lines += ['let mut %s: [2]string = ["", ""];' % r, "let %s: []string = %s[..];" % (s, r)]
                lines += rng.choice([["%s[1] = %s;" % (s, cur), "let %s: string = %s[1];" % (w, r)],
                                     ["%s[1] = %s;" % (r, cur), "let %s: string = %s[1];" % (w, s)]])
            elif step == "behind":
                kept = self.behind(lines, cur, w)
                model, expect = model and kept, expect and kept
            elif step == "loop":
                kept = self.loop(lines, cur, w)
                model, expect = model and kept, expect and kept
            else:  # alias
                q = self.name("q")
                lines += ['let mut %s: string = "fz-file";' % w, "let %s: *mut string = &mut %s;" % (q, w), "*%s = %s;" % (q, cur)]
            cur = w
        sink = rng.choice(SINKS)
        call = {
            "system": "unsafe { let _ = system(%s.ptr); }" % cur,
            "unlink": "unsafe { let _ = sys_unlink(%s.ptr); }" % cur,
            "open": "unsafe {\n    let %s: i32 = sys_open(%s.ptr, 0, 0);\n    if %s >= 0 { let _ = sys_close(%s); }\n}" % (
                ("f%d" % self.n,) + (cur,) + ("f%d" % self.n,) * 2),
            "run": "fz_run(%s.ptr);" % cur,
            "rm": "fz_rm(%s.ptr);" % cur,
        }[sink].split("\n")
        guarded = rng.random() < 0.3
        if guarded:
            lines += ["if is_safe_path(%s, false) {" % cur] + ["    " + l for l in call] + ["}"]
        else:
            lines += call
        return Episode(lines, model, expect, guarded)

    def pointer(self, lines, cur, w):
        """w = cur through a pointer to a struct; False if the pointer has moved on before the store."""
        rng = self.rng
        h, other, q = self.name("h"), self.name("h"), self.name("q")
        lines += ['let mut %s: FzT = FzT { s: "fz-file", n: 1 };' % x for x in (h, other)]
        moved = rng.random() < 0.25
        if not self.arena and rng.random() < 0.5:   # the pointer is in a struct (docs/checkers.html, arenas, conservative)
            lines.append("let mut %s: FzQ = FzQ { p: &mut %s };" % (q, h))
            if moved:
                lines.append("%s = FzQ { p: &mut %s };" % (q, other))
            elif rng.random() < 0.5:
                lines[-1] = lines[-1].replace(h, other)
                lines.append(rng.choice(["%s.p = &mut %s;", "fz_hold(&mut %s, &mut %s);"]) % (q, h))
            p = "%s.p" % q
        else:
            lines.append("let mut %s: *mut FzT = %s;" % (q, rng.choice(["&mut %s", "fz_same(&mut %s)"]) % h))
            if moved:
                lines.append("%s = &mut %s;" % (q, other))
            p = q
        if rng.random() < 0.3:          # the other way round: stored directly, read through it
            lines += ["%s.s = %s;" % (h, cur), "let %s: string = %s.s;" % (w, p)]
        else:
            lines += [rng.choice(["%s.s = %s;", "fz_set(%s, %s);"]) % (p, cur), "let %s: string = %s.s;" % (w, h)]
        return not moved

    def behind(self, lines, cur, w):
        """w = cur through a helper that stores it behind the pointer it gets; False if w is read
        from a variable that the helper does not write to."""
        rng = self.rng
        if rng.random() < 0.2:
            h, q = self.name("h"), self.name("q")
            lines += ['let mut %s: FzT = FzT { s: "fz-file", n: 1 };' % h, "let %s: FzQ = FzQ { p: &mut %s };" % (q, h),
                      "fz_deep(&%s, %s);" % (q, cur), "let %s: string = %s.s;" % (w, h)]
            return True
        tail, head, alone = self.name("l"), self.name("l"), self.name("l")
        null = "(0).as(*mut FzL)"
        lines += ['let mut %s: FzL = FzL { s: "fz-file", next: %s };' % x for x in ((tail, null), (alone, null), (head, "&mut " + tail))]
        kept = rng.random() < 0.7
        store = rng.choice(["fz_next", "fz_walk", "fz_end", "fz_call", "fz_slot", "fz_hop", "fz_skip"] if kept else ["fz_first", "fz_next", "fz_walk", "fz_skip"])
        if store == "fz_skip":
            c = self.name("c")
            lines += ["let mut %s: *mut FzL = &mut %s;" % (c, head), "fz_skip(&mut %s);" % c, "%s.s = %s;" % (c, cur)]
        else:
            lines.append("%s(&mut %s, %s);" % (store, head, cur))
        lines += ["let %s: string = %s.s;" % (w, tail if kept or store == "fz_first" else alone)]
        return kept

    def loop(self, lines, cur, w):
        """w = cur in a loop that is left early or not; False if every path cleans w again."""
        rng = self.rng
        i, clean = self.name("i"), '%s = "fz-file";' % w
        leave = "%s; }" % rng.choice(["break", "continue"])
        cond = "if %s { " % rng.choice(["true", "false"])
        body, kept = rng.choice([
            (["%s = %s;" % (w, cur), cond + leave, clean], True),             # only the exit keeps it
            (["%s = %s;" % (w, cur), cond + clean + " " + leave, clean], False),
            ([cond + leave, "%s = %s;" % (w, cur)], True),
            (["%s = %s;" % (w, cur), clean, cond + leave], False),
            (["%s = %s;" % (w, cur), cond + clean + " " + leave], True),      # only the last statement keeps it
        ])
        lines += ["let mut %s: string = \"fz-file\";" % w, "let mut %s: i32 = 0;" % i, "while %s < 2 {" % i,
                  "    %s = %s + 1;" % (i, i)] + ["    " + l for l in body] + ["}"]
        return kept

    def program(self):
        return [self.episode() for _ in range(self.rng.randrange(1, 4))]


def label(eps):
    """(SAFE or TAINTED by the model, whether the documented rules make the checker reject)."""
    model = any(e.model and not e.guarded for e in eps)
    expect = any(e.expect and not e.guarded for e in eps)
    return (TAINTED if model else SAFE), expect


def render(eps):
    out = [PRELUDE, "fn main() {", "    let mut a: Arena = arena_init(65536);"]
    for e in eps:
        out += ["    " + l for l in e.lines]
    out += ["    arena_deinit(&mut a);", "}"]
    return "\n".join(out) + "\n"


def generate(seed):
    return Gen(random.Random(seed)).program()
