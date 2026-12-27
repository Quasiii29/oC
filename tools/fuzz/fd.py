"""Random descriptor programs for the fd tracker (#146 phase 3), with their ground truth.

A program is a list of independent episodes. Each opens one descriptor and does something
with it: opened directly, through a helper that returns it, through `catch -1`, a `match`, a
`try` in a helper, or a socket from tcp_listen, into a variable or straight into the field of a
struct; then maybe copied, also through a function that gives it back, or stored in a struct field,
maybe returned from early, and closed directly, through a copy or field, by a helper that
always closes (directly, chained, in a defer), by one that closes only sometimes, in a defer,
twice, or not at all, maybe used after the close; some episodes run in a loop, and may leave it
early with break or continue, with the descriptor closed or not.

Ground truth is the model's, over every path (conditions are not evaluated, as in the
checker; loops run 0, 1 or 2 times):
  LEAK     a path ends with the descriptor open;
  DOUBLE   a path closes it twice;
  UAC      a path uses it after closing it;
  SAFE     none of these. Then the run-time oracle (tools/fuzz/syscount.py) must see as many
           successful closes as opens, and no failed close, on both backends.
A helper that closes in both branches of an if is safe, but by the documented rule it does not
take ownership (docs/checkers.html, F3): such programs are marked conservative.
"""

import random

SAFE, LEAK, DOUBLE, UAC = "safe", "leak", "double", "use-after-close"

PRELUDE = '''import "std/net.oc";
extern fn sys_open(path: *u8, flags: i32, mode: u32) -> i32;
extern fn sys_close(fd: i32) -> i32;
enum FzErr { Fail }
struct FzFd { fd: i32, n: i32 }

fn fz_null() -> *u8 { return "/dev/null".ptr; }

// A descriptor, or an error without one.
fn fz_open(ok: bool) -> i32!FzErr {
    if !ok { return Err(FzErr.Fail); }
    unsafe {
        let fd: i32 = sys_open(fz_null(), 0, 0);
        if fd < 0 { return Err(FzErr.Fail); }
        return Ok(fd);
    }
}

fn fz_same(fd: i32) -> i32 { return fd; }

fn fz_opener() -> i32 { unsafe { return sys_open(fz_null(), 0, 0); } }
fn fz_opener_field() -> i32 {
    let d: FzFd = FzFd { fd: fz_opener(), n: 1 };
    return d.fd;
}
fn fz_opener_set() -> i32 {
    let mut d: FzFd = FzFd { fd: -1, n: 1 };
    d.fd = fz_opener();
    return d.fd;
}
fn fz_opener_same() -> i32 {
    let fd: i32 = fz_opener();
    return fz_same(fd);
}

fn fz_closer(fd: i32) { unsafe { let _ = sys_close(fd); } }

fn fz_closer2(fd: i32) {
    let _ = fd + 1;
    fz_closer(fd);
}

fn fz_close_defer(fd: i32) {
    defer { unsafe { let _ = sys_close(fd); } }
    let _ = fd + 1;
}

fn fz_maybe_close(fd: i32, c: bool) {
    if c { unsafe { let _ = sys_close(fd); } }
}

fn fz_close_both(fd: i32, c: bool) {
    if c { unsafe { let _ = sys_close(fd); } } else { unsafe { let _ = sys_close(fd); } }
}
'''

OPENS = ["direct", "opener", "catch", "match", "try", "socket"]
CLOSES = ["direct", "helper", "chain", "defer_helper", "maybe", "both", "none", "twice", "defer", "exit", "exit_twice", "exit_return"]


class Episode:
    def __init__(self, lines, funcs, label, conservative):
        self.lines, self.funcs, self.label, self.conservative = lines, funcs, label, conservative


class Gen:
    def __init__(self, rng):
        self.rng = rng
        self.n = 0

    def episode(self):
        rng = self.rng
        self.n += 1
        k = self.n
        opening = rng.choice(OPENS)
        closing = rng.choices(CLOSES, weights=[4, 3, 2, 2, 1, 1, 1, 1, 3, 1, 1, 2])[0]
        alias = rng.choice(["none", "none", "copy", "field", "same", "through"])
        early = rng.random() < 0.3
        early_close = rng.random() < 0.5
        use_after = rng.random() < 0.15
        in_loop = rng.random() < 0.3
        cond = rng.choice(["true", "false"])
        ret = "return Ok(0);" if opening == "try" else "return;"
        if in_loop and opening != "try":       # a try episode is a function called in the loop
            ret = rng.choice([ret, "break;", "continue;"])

        # The descriptor's first place: a variable, or the field of a struct, set at once or later.
        place = "var" if opening == "match" else rng.choice(["var", "var", "held", "assigned"])
        d = "d%d" % k if place == "var" else "d%d.fd" % k

        def store(value):
            if place == "var":
                return ["let %s: i32 = %s;" % (d, value)]
            if place == "held":
                return ["let d%d: FzFd = FzFd { fd: %s, n: 1 };" % (k, value)]
            return ["let mut d%d: FzFd = FzFd { fd: -1, n: 1 };" % k, "%s = %s;" % (d, value)]

        body = []
        h = d                              # the name the descriptor is closed through
        if alias == "copy":
            body.append("let c%d: i32 = %s;" % (k, d))
            h = "c%d" % k
        elif alias == "same":
            body.append("let c%d: i32 = fz_same(%s);" % (k, d))
            h = "c%d" % k
        elif alias == "through":
            h = "fz_same(%s)" % d
        elif alias == "field":
            body.append("let s%d: FzFd = FzFd { fd: %s, n: 1 };" % (k, d))
            h = "s%d.fd" % k
        if closing == "defer":
            body.append("defer { unsafe { let _ = sys_close(%s); } }" % h)
        if early:
            close = "unsafe { let _ = sys_close(%s); } " % h if early_close else ""
            body.append("if %s { %s%s }" % (cond, close, ret))
        explicit = {
            "direct": ["unsafe { let _ = sys_close(%s); }" % h],
            "helper": ["fz_closer(%s);" % h],
            "chain": ["fz_closer2(%s);" % h],
            "defer_helper": ["fz_close_defer(%s);" % h],
            "maybe": ["fz_maybe_close(%s, %s);" % (h, cond)],
            "both": ["fz_close_both(%s, %s);" % (h, cond)],
            "none": [],
            "twice": ["unsafe { let _ = sys_close(%s); }" % h, "unsafe { let _ = sys_close(%s); }" % h],
            "defer": [],
            # closed on the way out of a loop of its own; only a return keeps that apart from the end
            "exit": self.exit_loop(k, h, cond, "break;"),
            "exit_twice": self.exit_loop(k, h, cond, rng.choice(["break;", "continue;"])) + ["unsafe { let _ = sys_close(%s); }" % h],
            "exit_return": self.exit_loop(k, h, cond, "return Ok(0);" if opening == "try" else "return;") + ["unsafe { let _ = sys_close(%s); }" % h],
        }[closing]
        body += explicit
        if use_after:
            body.append("print(%s >= 0);" % h)

        # The label, over every path.
        closes_always = closing in ("direct", "helper", "chain", "defer_helper", "both", "twice", "defer", "exit_twice", "exit_return")
        leak = (not closes_always) or (early and not early_close and closing != "defer")
        double = closing in ("twice", "exit_twice") or (early and early_close and closing == "defer")
        uac = use_after and closing not in ("none", "defer", "maybe")
        if use_after and closing in ("maybe", "exit"):
            uac = True                     # the path where it did close
        label = SAFE
        if leak:
            label = LEAK
        if double:
            label = DOUBLE
        if uac:
            label = UAC
        conservative = closing == "both" and label == SAFE

        funcs = []
        if opening in ("direct", "opener", "socket", "catch"):
            if opening == "direct":
                head = store("sys_open(fz_null(), 0, 0)")
            elif opening == "opener":
                head = store("fz_opener%s()" % rng.choice(["", "_field", "_set", "_same"]))
            elif opening == "socket":
                head = store("tcp_listen(ipv4_addr(127, 0, 0, 1), 0, 4) catch -1")
            else:
                head = store("fz_open(%s) catch -1" % rng.choice(["true", "false"]))
            if opening == "direct":
                lines = ["unsafe {"] + ["    " + l for l in head + ["if %s < 0 { return; }" % d] + body] + ["}"]
            elif opening == "opener":
                lines = head + ["if %s < 0 { return; }" % d] + body
            else:
                lines = head + ["if %s >= 0 {" % d] + ["    " + l for l in body] + ["}"]
        elif opening == "match":
            lines = ["match fz_open(%s) {" % rng.choice(["true", "false"]),
                     "    Ok(%s) => {" % d] + ["        " + l for l in body] + ["    }", "    Err(_) => {}", "}"]
        else:  # try, in a helper of its own
            name = "fz_ep%d" % k
            funcs.append("fn %s() -> i32!FzErr {\n%s    return Ok(0);\n}"
                         % (name, "".join("    %s\n" % l for l in store("try fz_open(true)") + body)))
            lines = ["let _ = %s() catch 0;" % name]
        if in_loop:
            n = rng.choice([0, 1, 2])
            lines = ["let mut i%d: i32 = 0;" % k, "while i%d < %d {" % (k, n), "    i%d = i%d + 1;" % (k, k)] + \
                    ["    " + l for l in lines] + ["}"]
        return Episode(lines, funcs, label, conservative)

    def exit_loop(self, k, h, cond, leave):
        """Closes h in a loop, and leaves the iteration at once."""
        n = self.rng.choice([0, 1, 2])
        return ["let mut j%d: i32 = 0;" % k, "while j%d < %d {" % (k, n), "    j%d = j%d + 1;" % (k, k),
                "    if %s { unsafe { let _ = sys_close(%s); } %s }" % (cond, h, leave), "}"]

    def program(self):
        return [self.episode() for _ in range(self.rng.randrange(1, 5))]


def label(eps):
    """(label, conservative): the first bad episode's label, else SAFE."""
    for e in eps:
        if e.label != SAFE:
            return e.label, False
    return SAFE, any(e.conservative for e in eps)


def render(eps):
    out = [PRELUDE]
    for e in eps:
        out += e.funcs
    out.append("fn main() {")
    for e in eps:
        out += ["    " + l for l in e.lines]
    out.append("}")
    return "\n".join(out) + "\n"


def generate(seed):
    return Gen(random.Random(seed)).program()
