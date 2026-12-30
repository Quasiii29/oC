"""File descriptors in variables, structs and structs in structs: opened, copied, closed, opened again,
by functions, through pointers, in nested blocks and branches. An interpreter follows every path, and says whether one of them uses a closed
descriptor, closes one twice or loses an open one. The checker used to lose track when a variable got
a new value while another one had its descriptor, and when a variable stood for one of two (#263)."""

import random

SAFE, WRONG = "safe", "wrong"

HEAD = """extern fn sys_open(path: *u8, flags: i32, mode: u32) -> i32;
extern fn sys_close(fd: i32) -> i32;
extern fn sys_write(fd: i32, buf: *u8, n: usize) -> i64;
struct Log { fd: i32, n: i64 }
struct App { k: i64, log: Log }
fn open_it() -> i32 { unsafe { return sys_open("/dev/null".ptr, 0, 0); } }
fn close_it(fd: i32) { unsafe { sys_close(fd); } }
fn shut_it(fd: i32) -> i32 { unsafe { return sys_close(fd); } }
fn shut_ok(fd: i32) -> bool { unsafe { if sys_close(fd) < 0 { return false; } } return true; }
fn kill(p: *i32) { close_it(*p); }
fn same(fd: i32) -> i32 { return fd; }
fn copy(fd: i32) -> i32 { let c = same(fd); return c; }
enum E { Bad }
fn keep(fd: i32) -> i32!E { return Ok(fd); }
fn pass(fd: i32) -> i32!E { let v: i32 = try keep(fd); return Ok(v); }
fn stop(log: *mut Log) { close_it(log.fd); }
fn end(app: *mut App) { stop(&mut app.log); }
fn end_all(app: App) { let l: Log = app.log; close_it(l.fd); }
fn put(fd: i32) { unsafe { let _ = sys_write(fd, "x".ptr, 0); } }
fn show(log: *Log) { if log.n > 5 { put(log.fd); } }
fn show_all(app: App) { show(&app.log); }
fn look(p: *i32) { put(*p); }
fn tag(log: *mut Log) { log.n = 1; }
fn tag_all(app: *mut App) { app.k = 2; tag(&mut app.log); }
fn renew(log: *mut Log) { close_it(log.fd); log.fd = open_it(); }
fn renew_all(app: *mut App) { stop(&mut app.log); app.log = Log { fd: open_it(), n: 0 }; }
fn renew_it(p: *mut i32) { close_it(*p); *p = open_it(); }
fn fill(log: *mut Log) { log.fd = open_it(); }
fn fill_it(p: *mut i32) { *p = open_it(); }
fn stop_both(a: *mut Log, b: *mut Log) { stop(a); stop(b); }
fn itself(log: *mut Log) -> *mut Log { return log; }
fn with(log: *mut Log, n: i64) -> *mut Log { log.n = n; return itself(log); }
fn stop_and(a: *mut Log, fd: i32) { stop(a); close_it(fd); }
fn f(n: i64) {
"""


class Wrong(Exception):
    pass


class Skip(Exception):
    """Too many paths, or one that closes -1."""


class Gen:
    """Places are x1, l1.fd or a1.log.fd, values ("open_it()", None), ("-1", None) or (text, place)."""

    def __init__(self, rng):
        self.rng, self.n = rng, 0

    def value(self, places):
        way = self.rng.random()
        if way < 0.45 or not places:
            return "open_it()", None
        if way < 0.55:
            return "-1", None
        v = self.rng.choice(places)
        return (v if way < 0.85 else rng_call(self.rng) % v), v

    def by_function(self, v, number, log, app):
        """A call that gets the descriptor in v: as a number, in its struct, or in the one around it."""
        ways = list(number)
        if v[0] != "x":
            ways += [w.replace("$", v[:-3]) for w in log]
        if v[0] == "a":
            ways += [w.replace("$", v.split(".")[0]) for w in app]
        return self.rng.choice(ways).replace("$", v)

    def block(self, places, depth):
        rng, out, places = self.rng, [], list(places)
        for _ in range(rng.randint(2, 6)):
            way = rng.random()
            if way < 0.25 or not places:
                self.n += 1
                v = rng.choice(("x%d", "x%d", "l%d.fd", "a%d.log.fd")) % self.n
                out.append(("let", v) + self.value(places))
                places.append(v)
            elif way < 0.5:
                v = rng.choice(places)
                out.append(("set", v) + self.value([p for p in places if p != v]))
            elif way < 0.55 and any(p[0] != "x" for p in places):
                a, b = rng.choice([p for p in places if p[0] != "x"]), rng.choice(places)
                out.append(("close", a, "stop_both(&mut %s, &mut %s);" % (a[:-3], b[:-3]) if b[0] != "x" else "stop_and(&mut %s, %s);" % (a[:-3], b)))
                out.append(("close", b, ""))
            elif way < 0.78:
                v = rng.choice(places)
                out.append(("close", v, self.by_function(v, ("close_it($);", "let _ = shut_it($);", "let _ = shut_ok($);", "kill(&$);"),
                    ("stop(&mut $);", "stop(itself(&mut $));", "stop(with(&mut $, n));"), ("end(&mut $);", "end_all($);"))))
            elif way < 0.81:
                out.append(("use", rng.choice(places), "print($ > 5);"))
            elif way < 0.85:
                v = rng.choice(places)
                out.append(("use", v, self.by_function(v, ("put($);", "look(&$);"), ("show(&$);",), ("show_all($);",))))
            elif way < 0.88 and any(p[0] != "x" for p in places):
                v = rng.choice([p for p in places if p[0] != "x"])
                out.append(("tag", v, self.by_function(v, (), ("tag(&mut $);",), ("tag_all(&mut $);",))))
            elif way < 0.89:
                v = rng.choice(places)
                out.append(("fill", v, self.by_function(v, ("fill_it(&mut $);",), ("fill(&mut $);",), ())))
            elif way < 0.91:
                v = rng.choice(places)
                out.append(("renew", v, self.by_function(v, ("renew_it(&mut $);",), ("renew(&mut $);",), ("renew_all(&mut $);",))))
            elif depth < 3:
                out.append(("if", self.block(places, depth + 1), self.block(places, depth + 1) if rng.random() < 0.4 else []))
        return out


def rng_call(rng):
    return rng.choice(("same(%s)", "copy(%s)", "keep(%s) catch -1", "pass(%s) catch -1"))


def render(block, conds, ind="    "):
    out = []
    for s in block:
        if s[0] == "let" and s[1][0] == "a":
            out.append("%slet mut %s: App = App { k: 0, log: Log { fd: %s, n: 1 } };" % (ind, s[1][:-7], s[2]))
        elif s[0] == "let" and s[1][0] == "l":
            out.append("%slet mut %s: Log = Log { fd: %s, n: 1 };" % (ind, s[1][:-3], s[2]))
        elif s[0] == "let":
            out.append("%slet mut %s: i32 = %s;" % (ind, s[1], s[2]))
        elif s[0] == "set":
            out.append("%s%s = %s;" % (ind, s[1], s[2]))
        elif s[0] in ("close", "use", "tag", "renew", "fill"):
            out += [ind + s[2].replace("$", s[1])] if s[2] else [] # "": by the statement before
        else:
            conds.append(1)
            out += ["%sif n > %d {" % (ind, len(conds))] + render(s[1], conds, ind + "    ")
            out += ([ind + "} else {"] + render(s[2], conds, ind + "    ") if s[2] else []) + [ind + "}"]
    return out


def paths(block):
    """Every way through the block, as a list of statements with ("begin",) and ("end",) around inner ones."""
    out = [[]]
    for s in block:
        if s[0] == "if":
            ways = [[("begin",)] + p + [("end",)] for arm in s[1:] for p in paths(arm)]
            out = [p + w for p in out for w in ways]
        else:
            out = [p + [s] for p in out]
        if len(out) > 300:
            raise Skip
    return out


def run(path):
    """Descriptors are the numbers 1, 2, ...; None is -1. The checker does not follow what a function
    opens in a struct or behind a pointer (dark), nor leaks of a struct that a function got (passed)."""
    held, closed, opened, scopes, dark, passed = {}, set(), 0, [[]], set(), set()

    def wrong(fd):
        raise Skip if fd in dark else Wrong

    def lost(fd):
        if fd is not None and fd not in closed and fd not in held.values():
            raise Skip if fd in passed else Wrong

    for s in path + [("end",)]:
        if s[0] == "begin":
            scopes.append([])
        elif s[0] == "end":
            for v in scopes.pop():
                lost(held.pop(v))
        elif s[0] == "close":
            if held[s[1]] is None:
                raise Skip
            if held[s[1]] in closed:
                wrong(held[s[1]])
            closed.add(held[s[1]])
        elif s[0] == "tag":
            passed.add(held[s[1]])
        elif s[0] == "fill":
            old = held[s[1]]
            opened += 1
            dark.add(opened)
            passed.add(opened)
            held[s[1]] = opened
            if old is not None and old not in closed and old not in held.values():
                raise Skip                                     # lost where the checker does not look
        elif s[0] == "renew":
            if held[s[1]] is None:
                raise Skip
            if held[s[1]] in closed:
                wrong(held[s[1]])
            closed.add(held[s[1]])
            opened += 1
            dark.add(opened)
            passed.add(opened)
            held[s[1]] = opened
        else:
            source = s[1] if s[0] == "use" else s[3]
            if source and held[source] in closed:
                wrong(held[source])
            if s[0] == "use":
                if "show" in s[2]:
                    passed.add(held[s[1]])
                continue
            fd = held[source] if source else None
            if s[2] == "open_it()":
                opened += 1
                fd = opened
            old = held.get(s[1])
            held[s[1]] = fd
            if s[0] == "let":
                scopes[-1].append(s[1])
            lost(old)


def generate(seed):
    """(source, label)"""
    rng = random.Random(seed)
    while True:
        block, label = Gen(rng).block([], 0), SAFE
        try:
            for path in paths(block):
                try:
                    run(path)
                except Wrong:
                    label = WRONG
        except Skip:
            continue
        if label == SAFE or rng.random() < 0.2:                # most random ones are wrong
            return HEAD + "\n".join(render(block, [])) + "\n}\nfn main() { f(1); }\n", label
