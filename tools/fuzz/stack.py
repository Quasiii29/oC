"""Random stack-depth programs for frame probing and the stack-overflow panic (#143, #146 phase 5).

Each program is a chain of functions with frames from a few bytes to more than the whole stack
(probed a page at a time above 4 KiB), called by a main whose frame can be as large. One of them
may recurse to a random depth or without end. Every frame's array is read after the call it
makes, so the frames stay live (no tail calls). The model estimates the stack the program needs and keeps only clear cases, run with
an 8 MiB stack limit:
  FITS      at most 2 MiB: it must exit 0 and print the checksum the model computes;
  OVERFLOW  at least 32 MiB, or unbounded recursion: it must exit 1 with
            "panic: stack overflow" (never a bare SIGSEGV, never output from a frame that
            could not exist).
"""

import random

FITS, OVERFLOW = "fits", "overflow"
LIMIT = 8 << 20
OVERHEAD = 256               # per frame, beyond its array (saved registers, temporaries)
SIZES = [16, 200, 4096, 4097, 20000, 65536, 300000, 1 << 20, 3 << 20, 40 << 20]


class Fn:
    def __init__(self, k, size, recurse):
        self.k, self.size, self.recurse = k, size, recurse
        self.in_main = 0        # of the first function: bytes of main's own array


def checksum(fns, i, n):
    """What fz_f<i>(n) returns, following the source in render(). Each function calls at most
    one other, so the calls form one path and the result is a sum over its frames."""
    total = 0
    while True:
        f = fns[i]
        a = {0: n % 251, f.size - 1: 7}   # every size is at least 16
        total += a[0] + a[f.size - 1] + a.get(n % f.size, 0)
        if f.recurse == "bounded" and n > 0:
            n -= 1
        elif f.recurse != "bounded" and i + 1 < len(fns):
            i += 1
        else:
            return total % (1 << 64)


def need(fns, depth):
    """Bytes of stack the program needs (None: unbounded). The calls go down the chain until
    a recursive function, which calls only itself."""
    total = fns[0].in_main
    for f in fns:
        if f.recurse == "unbounded":
            return None
        if f.recurse == "bounded":
            return total + (depth + 1) * (f.size + OVERHEAD)
        total += f.size + OVERHEAD
    return total


def generate(seed):
    """(functions, depth, label, expected stdout)."""
    rng = random.Random(seed)
    while True:
        k = rng.randrange(1, 4)
        fns = [Fn(i, rng.choice(SIZES), "none") for i in range(k)]
        fns[0].in_main = rng.choice([0, 0] + SIZES)
        rec = rng.random()
        if rec < 0.5:
            rng.choice(fns).recurse = "bounded"
        elif rec < 0.6:
            fns[-1].recurse = "unbounded"
        depth = rng.choice([0, 1, 5, 50, 300, 2000, 30000])
        n = need(fns, depth)
        if n is None or n >= 4 * LIMIT:
            return fns, depth, OVERFLOW, None
        if n <= LIMIT // 4:
            return fns, depth, FITS, "%d\n" % checksum(fns, 0, depth)


def render(fns, depth):
    out = []
    for i, f in enumerate(fns):
        if f.recurse == "bounded":
            call = "    if n > 0 { r = r + fz_f%d(n - 1); }" % i
        elif f.recurse == "unbounded":
            call = "    r = r + fz_f%d(n + 1);" % i
        elif i + 1 < len(fns):
            call = "    r = r + fz_f%d(n);" % (i + 1)
        else:
            call = ""
        out += [
            "fn fz_f%d(n: u64) -> u64 {" % i,
            "    let mut a: [%d]u8 = [0];" % f.size,
            "    a[0] = (n % 251).as(u8);",
            "    a[%d] = 7;" % (f.size - 1),
            "    let mut r: u64 = a[0].as(u64) + a[%d].as(u64);" % (f.size - 1),
        ]
        if call:
            out.append(call)
        out += ["    return r + a[(n %% %d).as(usize)].as(u64);" % f.size, "}", ""]
    out += ["fn main() {"]
    if fns[0].in_main:
        out += ["    let mut a: [%d]u64 = [0];" % (fns[0].in_main // 8), "    a[1] = fz_f0(%d);" % depth, "    print(a[1]);", "}"]
    else:
        out += ["    print(fz_f0(%d));" % depth, "}"]
    return "\n".join(out) + "\n"
