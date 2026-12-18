"""Random taint-flow programs for the taint checker (#146 phase 4), with their ground truth.

Each episode makes a value, external input (env_get) or a constant, passes it through a chain
of steps (a copy, a view, a concatenation, a struct field, an array element, an out parameter,
a helper that returns it) and hands the result to a sink (system, sys_unlink, sys_open, or a
wrapper function around one), optionally inside `if is_safe_path(...)`.

Ground truth, from the model (docs/checkers.html, taint):
  TAINTED  some episode passes external input to a sink without the is_safe_path guard;
  SAFE     none does.
Two steps are the documented edges of the checker, reported as known classes, not failures:
  clean_field   a clean field read from a struct that also holds input: safe, but the checker
                taints a struct as a whole (conservative) -> false-positive-struct-field;
  alias         input written through a pointer alias of another variable: unsafe, but aliases
                are out of scope -> hole-alias.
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

fn is_safe_path(s: string, allow_backslash: bool) -> bool {
    return s.len > 0 && s.len < 64 && !allow_backslash;
}

fn fz_pass(s: string) -> string { return s; }

fn fz_put(o: *mut string, v: string) { *o = v; }

fn fz_run(c: *u8) { unsafe { let _ = system(c); } }

fn fz_rm(p: *u8) { unsafe { let _ = sys_unlink(p); } }
'''

STEPS = ["copy", "view", "concat", "field", "array", "out", "pass", "clean_field", "alias"]
SINKS = ["system", "unlink", "open", "run", "rm"]


class Episode:
    """model: the value reaching the sink is input; expect: what the documented rules let the
    checker see (they differ only after a clean_field or alias step)."""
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
        lines = ['let %s: string = %s;' % (v, 'env_get(&mut a, "FZ_IN")' if tainted else '"fz-file"')]
        model = expect = tainted
        cur = v
        for _ in range(rng.randrange(0, 4)):
            step = rng.choices(STEPS, weights=[3, 3, 2, 2, 2, 2, 2, 1, 1])[0]
            w = self.name("w")
            if step == "copy":
                lines.append("let %s: string = %s;" % (w, cur))
            elif step == "view":
                lines.append("let %s: string = trim(%s);" % (w, cur))
            elif step == "concat":
                lines.append('let %s: string = str_concat(&mut a, %s, "x");' % (w, cur))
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
            else:  # alias
                q = self.name("q")
                lines += ['let mut %s: string = "fz-file";' % w, "let %s: *mut string = &mut %s;" % (q, w), "*%s = %s;" % (q, cur)]
                expect = False             # model: unchanged, w now holds the input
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
