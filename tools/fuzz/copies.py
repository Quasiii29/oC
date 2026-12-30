"""File descriptors in variables and struct fields: opened, copied, closed, opened again, in nested
blocks and branches. An interpreter follows every path, and says whether one of them uses a closed
descriptor, closes one twice or loses an open one. The checker used to lose track when a variable got
a new value while another one had its descriptor, and when a variable stood for one of two (#263)."""

import random

SAFE, WRONG = "safe", "wrong"

HEAD = """extern fn sys_open(path: *u8, flags: i32, mode: u32) -> i32;
extern fn sys_close(fd: i32) -> i32;
struct Log { fd: i32, n: i64 }
fn open_it() -> i32 { unsafe { return sys_open("/dev/null".ptr, 0, 0); } }
fn close_it(fd: i32) { unsafe { sys_close(fd); } }
fn shut_it(fd: i32) -> i32 { unsafe { return sys_close(fd); } }
fn shut_ok(fd: i32) -> bool { unsafe { if sys_close(fd) < 0 { return false; } } return true; }
fn same(fd: i32) -> i32 { return fd; }
enum E { Bad }
fn keep(fd: i32) -> i32!E { return Ok(fd); }
fn stop(log: *mut Log) { close_it(log.fd); }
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
    """Places are x1 or l1.fd, values ("open_it()", None), ("-1", None) or (text, place)."""

    def __init__(self, rng):
        self.rng, self.n = rng, 0

    def value(self, places):
        way = self.rng.random()
        if way < 0.45 or not places:
            return "open_it()", None
        if way < 0.55:
            return "-1", None
        v = self.rng.choice(places)
        return (v if way < 0.85 else "same(%s)" % v if way < 0.93 else "keep(%s) catch -1" % v), v

    def block(self, places, depth):
        rng, out, places = self.rng, [], list(places)
        for _ in range(rng.randint(2, 6)):
            way = rng.random()
            if way < 0.25 or not places:
                self.n += 1
                v = ("x%d" if rng.random() < 0.65 else "l%d.fd") % self.n
                out.append(("let", v) + self.value(places))
                places.append(v)
            elif way < 0.5:
                v = rng.choice(places)
                out.append(("set", v) + self.value([p for p in places if p != v]))
            elif way < 0.55 and any(p[0] == "l" for p in places):
                a, b = rng.choice([p for p in places if p[0] == "l"]), rng.choice(places)
                out.append(("close", a, "stop_both(&mut %s, &mut %s);" % (a[:-3], b[:-3]) if b[0] == "l" else "stop_and(&mut %s, %s);" % (a[:-3], b)))
                out.append(("close", b, ""))
            elif way < 0.78:
                v = rng.choice(places)
                out.append(("close", v, rng.choice(("stop(&mut %s);", "stop(itself(&mut %s));", "stop(with(&mut %s, n));")) % v[:-3] if v[0] == "l" and rng.random() < 0.5 else rng.choice(("close_it(%s);", "let _ = shut_it(%s);", "let _ = shut_ok(%s);")) % v))
            elif way < 0.83:
                out.append(("use", rng.choice(places)))
            elif depth < 3:
                out.append(("if", self.block(places, depth + 1), self.block(places, depth + 1) if rng.random() < 0.4 else []))
        return out


def render(block, conds, ind="    "):
    out = []
    for s in block:
        if s[0] == "let" and s[1][0] == "l":
            out.append("%slet mut %s: Log = Log { fd: %s, n: 1 };" % (ind, s[1][:-3], s[2]))
        elif s[0] == "let":
            out.append("%slet mut %s: i32 = %s;" % (ind, s[1], s[2]))
        elif s[0] == "set":
            out.append("%s%s = %s;" % (ind, s[1], s[2]))
        elif s[0] == "close":
            out += [ind + s[2]] if s[2] else []                # "": by the statement before
        elif s[0] == "use":
            out.append("%sprint(%s > 5);" % (ind, s[1]))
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
    """Descriptors are the numbers 1, 2, ...; None is -1."""
    held, closed, opened, scopes = {}, set(), 0, [[]]

    def lost(fd):
        if fd is not None and fd not in closed and fd not in held.values():
            raise Wrong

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
                raise Wrong
            closed.add(held[s[1]])
        else:
            source = s[1] if s[0] == "use" else s[3]
            if source and held[source] in closed:
                raise Wrong
            if s[0] == "use":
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
