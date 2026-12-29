#!/usr/bin/env python3
"""oC fuzzer (issue #68).

  python3 tools/fuzz/run.py [--budget N] [--seed S] [--mode MODES] [--jobs J]
                            [--out DIR] [--occ PATH]

lifetime: random arena programs (tools/fuzz/lifetime.py) with a known ground truth. The
  validator's verdict is compared with it, and every accepted SAFE program is run with
  --arena-poison on both backends: it must exit 0 and print exactly what the model predicts.
    accepted + unsafe       -> hole            (and running it must fault)
    accepted + path-unsafe  -> hole-path       (an unsafe path that this run does not take)
    rejected + safe         -> false-positive
    accepted + safe, but faults / prints something else -> fault-on-safe / wrong-output
arith: random expressions (tools/fuzz/arith.py); C and native must agree on stdout, stderr
  and exit status.
escape: stack borrows stored along many paths (tools/fuzz/escape.py), labeled by the model.
    accepted + escape       -> hole
    rejected + safe         -> false-positive (false-positive-nested-holder is a known,
                               documented conservative case)
    accepted + safe, but prints something else than the model on a backend -> wrong-output /
                               backend-mismatch
fd: descriptors opened, moved and closed along many paths (tools/fuzz/fd.py), labeled by the
  model (leak, double close, use after close, or safe).
    accepted + not safe     -> hole
    rejected + safe         -> false-positive (false-positive-close-in-branches is a known,
                               documented conservative case)
    accepted + safe, but at run time (tools/fuzz/syscount.py, ptrace) the opens and closes do
    not balance, a close fails or the exit status is not 0, on a backend -> runtime-imbalance
  Linux x86_64 only (the oracle traces syscalls).
taint: input passed through copies, views, fields, arrays, out parameters and helpers to a
  command or path sink, maybe behind is_safe_path (tools/fuzz/taint.py), labeled by the model.
  Compiled, not run.
stored: memory of an arena that called functions store, link and read (tools/fuzz/stored.py), labeled
  by the model.
    accepted + escape       -> hole
    rejected + safe         -> false-positive (false-positive-own-arena is known: the checker goes
                               by types there)
    accepted + safe, but prints something else than the model on a backend -> wrong-output /
                               backend-mismatch
stack: chains of functions with frames up to more than the stack, recursing to a random depth
  or without end (tools/fuzz/stack.py), run with an 8 MiB stack limit on both backends.
    fits (<= 2 MiB)         -> must exit 0 and print the model's checksum, else wrong-output
    overflow (>= 32 MiB)    -> must exit 1 with "panic: stack overflow", else no-panic
  Linux x86_64 only.
    accepted + tainted      -> hole
    rejected + safe         -> false-positive (false-positive-struct-field, a clean field of a
                               struct that also holds input, is known: conservative)

order: expressions and assignments with calls that print, change variables or fail
  (tools/fuzz/order.py). The model says what a program prints; both backends must print it.

flow: functions with nested loops, match, defer, early returns, try, catch, names declared again
  and generics (tools/fuzz/flow.py). An interpreter says what a program prints and whether it
  panics; both backends must agree with it.

wrong: programs of tests/parity and examples with an unknown name put somewhere into them
  (tools/fuzz/wrong.py). Only checked, not run.
    accepted                -> hole
    the compiler panics     -> crash

refs: references to locals of nested blocks, copied through pointers, slices, structs with two of
  them, arrays and calls (tools/fuzz/refs.py), labeled by the model. Only checked, not run.
    accepted + wrong        -> hole
    rejected + safe         -> false-positive (false-positive-whole-struct is known: the checker
                               looks at a struct as a whole)

copies: descriptors in variables and fields, copied, closed and opened again in nested blocks
  (tools/fuzz/copies.py), labeled by an interpreter that follows every path. Only checked, not run.
slices: slices of an array that may be changed and of one that may not, copied through variables,
  structs, arrays and pointers in branches and loops, and one write (tools/fuzz/slices.py), labeled
  by an interpreter that follows every state. Only checked, not run.
    accepted + wrong        -> hole
    rejected + safe         -> false-positive-some-path (known: after a branch, the checker keeps
                               what holds on either path)

kinds: every operation on every kind of value, most of them wrong (tools/fuzz/kinds.py), without
  unsafe.
    accepted, but does not build or dies by a signal on a backend -> hole
    accepted + the backends print something else -> backend-mismatch
    the compiler panics     -> crash

modules: programs of up to six files that use names of each other (tools/fuzz/modules.py). The
  model knows what each file sees.
    accepted + has errors   -> hole
    the wrong errors        -> wrong-errors
    rejected + has none     -> false-positive
    prints something else than the model on a backend -> wrong-output
    the index for editors names another declaration   -> wrong-index
    the compiler panics     -> crash

Each finding is minimized (statements removed while the same finding reproduces) and written
to DIR (default fuzz-findings/) with its seed and evidence, one of several files to a folder
with its app.oc. Exit status 1 if anything was
found. Seeds are deterministic: program i of a run uses seed S + i.
"""

import argparse
import copy
import multiprocessing
import os
import random
import re
import subprocess
import sys
import tempfile
import time
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import arith       # noqa: E402
import escape      # noqa: E402
import fd as fdgen # noqa: E402
import flow        # noqa: E402
import kinds       # noqa: E402
import refs        # noqa: E402
import copies      # noqa: E402
import slices      # noqa: E402
import lifetime    # noqa: E402
import modules     # noqa: E402
import order       # noqa: E402
import syscount    # noqa: E402
import stack       # noqa: E402
import stored      # noqa: E402
import taint       # noqa: E402
import unsafe_check  # noqa: E402
import wrong       # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXE = ".exe" if os.name == "nt" else ""
OCC = os.path.join(ROOT, "bin", "occ" + EXE)
# Words the validator uses for lifetime errors; any other compile error means the generator
# produced an invalid program.
LIFETIME_WORDS = ("use-after-free", "arena", "escape", "borrow", "live long enough", "dangling", "invalidated")
# Reported, but not a failure: the validator tracks a local array or struct as a whole, so
# after one arena's reset every element of an aggregate that also held its pointers counts as
# dangling (conservative, documented). The generator names aggregates h<N> and r<N>.
# A callee that stores through a pointer it reads from memory is assumed to keep the reference
# anywhere (docs/checkers.html, escape checker, conservative).
# A helper that closes its descriptor in every branch of an if does not take ownership (F3).
KNOWN = {"false-positive-whole-struct", "false-positive-some-path", "false-positive-aggregate", "false-positive-nested-holder", "false-positive-close-in-branches",
         # docs/checkers.html, taint: a struct is tainted as a whole.
         "false-positive-struct-field",
         # docs/checkers.html, arenas: a pointer read from an arena's memory, judged by its type.
         "false-positive-own-arena"}
FD_WORDS = ("file descriptor", "double close")
ESCAPE_WORDS = ("live long enough", "escapes enclosing scope", "cannot return reference", "may store it through",
                "use-after-free", "cross-arena escape")


LONG_FORM = re.compile(r"(?<![\w.\])*])(\*?\w[\w.\[\]]*) = \1 (<<|>>|[-+*/%&|^]) ([^;]*);")


def shorten(src):
    """Writes some `x = x + y;` as `x += y;`. The text decides which, so that a smaller version of a
    program, with the same line, is written the same way."""
    def one(m):
        depth = 0
        for c in m.group(3):  # y has to be one operand: x - y + z is not x -= y + z
            depth += (c in "([") - (c in ")]")
            if c == " " and depth == 0:
                return m.group(0)
        return "%s %s= %s;" % m.groups() if zlib.crc32(m.group(0).encode()) % 2 else m.group(0)
    return LONG_FORM.sub(one, src)


def build(src, path, backend):
    """(ok, compiler output). The source is written to path + '.oc'."""
    with open(path + ".oc", "w") as f:
        f.write(shorten(src))
    p = subprocess.run([OCC, "build", path + ".oc", "-o", path, "--backend", backend, "--arena-poison"],
                       capture_output=True, text=True, cwd=ROOT, timeout=60)
    return p.returncode == 0, (p.stdout + p.stderr).strip()


def execute(path):
    exe = path + EXE if EXE and os.path.exists(path + EXE) else path
    try:
        p = subprocess.run([exe], capture_output=True, timeout=10)
        out = p.stdout.decode("latin-1")
        err = p.stderr.decode("latin-1")
        if os.name == "nt":
            out = out.replace("\r\n", "\n")
            err = err.replace("\r\n", "\n")
        return p.returncode, out, err
    except subprocess.TimeoutExpired:
        return "timeout", "", ""


def first_error(msg):
    for line in msg.splitlines():
        if "error" in line:
            return line
    return msg.splitlines()[0] if msg else ""


# ---------------------------------------------------------------------------------------
# lifetime mode
# ---------------------------------------------------------------------------------------

def lifetime_verdict(body, work):
    """(category or None, details, label, compile_ok) for one statement tree."""
    lab, expected = lifetime.label(body)
    src = lifetime.render(body)
    path = os.path.join(work, "lt")
    ok, msg = build(src, path, "native")
    if not ok:
        if not any(w in msg for w in LIFETIME_WORDS):
            return "gen-error", first_error(msg), lab, ok
        if lab == lifetime.SAFE:
            err = first_error(msg)
            if "variable 'h" in err or "variable 'r" in err or "variable 'q" in err:
                return "false-positive-aggregate", err, lab, ok
            return "false-positive", err, lab, ok
        return None, "", lab, ok
    if lab == lifetime.UNSAFE:
        rc, out, err = execute(path)
        return "hole", "accepted; running it under --arena-poison: exit %s" % rc, lab, ok
    if lab == lifetime.PATH_UNSAFE:
        return "hole-path", "accepted, although a path not taken here uses freed memory", lab, ok
    want = "".join(line + "\n" for line in expected)
    rc, out, err = execute(path)
    if rc != 0:
        return "fault-on-safe", "native, --arena-poison: exit %s %s" % (rc, err.strip()[:200]), lab, ok
    if out != want:
        return "wrong-output", "native printed %r, expected %r" % (out[:200], want[:200]), lab, ok
    ok_c, msg_c = build(src, path + "_c", "c")
    if not ok_c:
        return "backend-mismatch", "native accepts, C backend: " + first_error(msg_c), lab, ok
    rc_c, out_c, err_c = execute(path + "_c")
    if (rc_c, out_c) != (0, want):
        return "backend-mismatch", "C backend: exit %s, printed %r" % (rc_c, out_c[:200]), lab, ok
    return None, "", lab, ok


def lifetime_job(args):
    seed, = args
    phase = "ABC"[seed % 3]
    body, _, _ = lifetime.generate(seed, phase)
    with tempfile.TemporaryDirectory() as work:
        cat, details, lab, ok = lifetime_verdict(body, work)
    return {"mode": "lifetime", "seed": seed, "phase": phase, "label": lab, "accepted": ok,
            "category": cat, "details": details}


def positions(body, prefix=()):
    """Paths (block indices..., statement index) of every statement, outermost first."""
    out = []
    for i, s in enumerate(body):
        out.append(prefix + (i,))
        for j, block in enumerate(s.children()):
            out += positions(block, prefix + (i, j))
    return out


def locate(body, pos):
    """(block, index) for a path from positions()."""
    block = body
    for k in range(0, len(pos) - 1, 2):
        block = block[pos[k]].children()[pos[k + 1]]
    return block, pos[-1]


def minimize_lifetime(body, category, work):
    def same(candidate):
        try:
            cat, _, _, _ = lifetime_verdict(candidate, work)
        except (KeyError, IndexError):
            return False   # a removed declaration: the model cannot run it either
        return cat == category

    changed = True
    while changed:
        changed = False
        for pos in reversed(positions(body)):
            cand = copy.deepcopy(body)
            block, i = locate(cand, pos)
            replacements = [[]]
            if isinstance(block[i], lifetime.If):
                replacements += [block[i].then, block[i].els]
            elif isinstance(block[i], lifetime.While):
                replacements.append(block[i].body)
            for rep in replacements:
                trial = copy.deepcopy(cand)
                tb, ti = locate(trial, pos)
                tb[ti:ti + 1] = copy.deepcopy(rep)
                if same(trial):
                    body, changed = trial, True
                    break
            if changed:
                break
    return lifetime.render(body)


# ---------------------------------------------------------------------------------------
# arith mode
# ---------------------------------------------------------------------------------------

def arith_verdict(decls, stmts, work):
    src = arith.render(decls, stmts)
    path = os.path.join(work, "ar")
    ok_n, msg_n = build(src, path + "_n", "native")
    ok_c, msg_c = build(src, path + "_c", "c")
    if not ok_n and not ok_c:
        return "gen-error", first_error(msg_n)
    if ok_n != ok_c:
        which = "native" if not ok_n else "C"
        msg = msg_n if not ok_n else msg_c
        if "native codegen error" in msg:
            return "native-limit", first_error(msg)
        return "backend-mismatch", "only the %s backend rejects it: %s" % (which, first_error(msg))
    rn, rc = execute(path + "_n"), execute(path + "_c")
    if rn != rc:
        return "backend-mismatch", "native: exit %s out %r err %r | C: exit %s out %r err %r" % (
            rn[0], rn[1][-120:], rn[2][:120], rc[0], rc[1][-120:], rc[2][:120])
    return None, ""


def arith_job(args):
    seed, = args
    decls, stmts = arith.generate(seed)
    with tempfile.TemporaryDirectory() as work:
        cat, details = arith_verdict(decls, stmts, work)
    return {"mode": "arith", "seed": seed, "category": cat, "details": details}


def minimize_arith(decls, stmts, category, work):
    lines = decls + stmts
    nd = len(decls)
    changed = True
    while changed:
        changed = False
        for i in reversed(range(len(lines))):
            trial = lines[:i] + lines[i + 1:]
            d = nd - (1 if i < nd else 0)
            if arith_verdict(trial[:d], trial[d:], work)[0] == category:
                lines, nd, changed = trial, d, True
                break
    return arith.render(lines[:nd], lines[nd:])


# ---------------------------------------------------------------------------------------
# escape mode
# ---------------------------------------------------------------------------------------

def escape_verdict(acts, work):
    """(category or None, details, label, compile_ok)."""
    lab, want, nested = escape.label(acts)
    src = escape.render(acts)
    path = os.path.join(work, "es")
    ok, msg = build(src, path, "native")
    if not ok:
        if not any(w in msg for w in ESCAPE_WORDS):
            return "gen-error", first_error(msg), lab, ok
        if lab == escape.SAFE:
            return ("false-positive-nested-holder" if nested else "false-positive"), first_error(msg), lab, ok
        return None, "", lab, ok
    if lab == escape.ESCAPE:
        rc, out, err = execute(path)
        return "hole", "accepted; running it: exit %s, printed %r" % (rc, out[:200]), lab, ok
    want_s = "".join(line + "\n" for line in want)
    rc, out, err = execute(path)
    if (rc, out) != (0, want_s):
        return "wrong-output", "native: exit %s, printed %r, expected %r" % (rc, out[:200], want_s[:200]), lab, ok
    ok_c, msg_c = build(src, path + "_c", "c")
    if not ok_c:
        return "backend-mismatch", "native accepts, C backend: " + first_error(msg_c), lab, ok
    rc_c, out_c, _ = execute(path + "_c")
    if (rc_c, out_c) != (0, want_s):
        return "backend-mismatch", "C backend: exit %s, printed %r" % (rc_c, out_c[:200]), lab, ok
    return None, "", lab, ok


def escape_job(args):
    seed, = args
    acts = escape.generate(seed)
    with tempfile.TemporaryDirectory() as work:
        cat, details, lab, ok = escape_verdict(acts, work)
    return {"mode": "escape", "seed": seed, "label": lab, "accepted": ok, "category": cat, "details": details}


# ---------------------------------------------------------------------------------------
# fd mode
# ---------------------------------------------------------------------------------------

def fd_verdict(eps, work):
    """(category or None, details, label, compile_ok)."""
    lab, conservative = fdgen.label(eps)
    src = fdgen.render(eps)
    path = os.path.join(work, "fd")
    ok, msg = build(src, path, "native")
    if not ok:
        if not any(w in msg for w in FD_WORDS):
            return "gen-error", first_error(msg), lab, ok
        if lab == fdgen.SAFE:
            return ("false-positive-close-in-branches" if conservative else "false-positive"), first_error(msg), lab, ok
        return None, "", lab, ok
    if lab != fdgen.SAFE:
        o, c, b, e = syscount.count(path)
        return "hole", "accepted a %s; at run time: opened %d closed %d badclose %d exit %s" % (lab, o, c, b, e), lab, ok
    ok_c, msg_c = build(src, path + "_c", "c")
    if not ok_c:
        return "backend-mismatch", "native accepts, C backend: " + first_error(msg_c), lab, ok
    for backend, exe in (("native", path), ("c", path + "_c")):
        o, c, b, e = syscount.count(exe)
        if o != c or b != 0 or e != 0:
            return "runtime-imbalance", "%s: opened %d closed %d badclose %d exit %s" % (backend, o, c, b, e), lab, ok
    return None, "", lab, ok


def fd_job(args):
    seed, = args
    eps = fdgen.generate(seed)
    with tempfile.TemporaryDirectory() as work:
        cat, details, lab, ok = fd_verdict(eps, work)
    return {"mode": "fd", "seed": seed, "label": lab, "accepted": ok, "category": cat, "details": details}


# ---------------------------------------------------------------------------------------
# taint mode
# ---------------------------------------------------------------------------------------

def taint_verdict(eps, work):
    """(category or None, details, label, compile_ok)."""
    lab, expect_reject = taint.label(eps)
    src = taint.render(eps)
    path = os.path.join(work, "tt")
    ok, msg = build(src, path, "native")
    if not ok:
        if "tainted" not in msg:
            return "gen-error", first_error(msg), lab, ok
        if lab == taint.SAFE:
            return ("false-positive-struct-field" if expect_reject else "false-positive"), first_error(msg), lab, ok
        return None, "", lab, ok
    if lab == taint.TAINTED:
        return "hole", "accepted input reaching a sink", lab, ok
    return None, "", lab, ok


def taint_job(args):
    seed, = args
    eps = taint.generate(seed)
    with tempfile.TemporaryDirectory() as work:
        cat, details, lab, ok = taint_verdict(eps, work)
    return {"mode": "taint", "seed": seed, "label": lab, "accepted": ok, "category": cat, "details": details}


# ---------------------------------------------------------------------------------------
# stored mode
# ---------------------------------------------------------------------------------------

def stored_verdict(acts, work):
    """(category or None, details, label, compile_ok)."""
    lab, was_out, mixed, want = stored.label(acts)
    src = stored.render(acts)
    path = os.path.join(work, "st")
    ok, msg = build(src, path, "native")
    if lab == stored.INVALID or (not ok and not any(w in msg for w in LIFETIME_WORDS)):
        return "gen-error", first_error(msg), lab, ok
    if not ok:
        if lab == stored.SAFE and not was_out:
            return ("false-positive-own-arena" if mixed else "false-positive"), first_error(msg), lab, ok
        return None, "", lab, ok
    if lab == stored.ESCAPE:
        rc, out, err = execute(path)
        return "hole", "accepted; running it: exit %s, printed %r" % (rc, out[:200]), lab, ok
    want_s = "".join(line + "\n" for line in want)
    rc, out, err = execute(path)
    if (rc, out) != (0, want_s):
        return "wrong-output", "native: exit %s, printed %r, expected %r" % (rc, out[:200], want_s[:200]), lab, ok
    ok_c, msg_c = build(src, path + "_c", "c")
    if not ok_c:
        return "backend-mismatch", "native accepts, C backend: " + first_error(msg_c), lab, ok
    rc_c, out_c, _ = execute(path + "_c")
    if (rc_c, out_c) != (0, want_s):
        return "backend-mismatch", "C backend: exit %s, printed %r" % (rc_c, out_c[:200]), lab, ok
    return None, "", lab, ok


def stored_job(args):
    seed, = args
    acts = stored.generate(seed)
    with tempfile.TemporaryDirectory() as work:
        cat, details, lab, ok = stored_verdict(acts, work)
    return {"mode": "stored", "seed": seed, "label": lab, "accepted": ok, "category": cat, "details": details}


# ---------------------------------------------------------------------------------------
# stack mode
# ---------------------------------------------------------------------------------------

def stack_limits():
    import resource
    resource.setrlimit(resource.RLIMIT_STACK, (stack.LIMIT, stack.LIMIT))
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))


def stack_job(args):
    seed, = args
    fns, depth, lab, want = stack.generate(seed)
    src = stack.render(fns, depth)
    cat, details = None, ""
    with tempfile.TemporaryDirectory() as work:
        for backend in ("native", "c"):
            path = os.path.join(work, "st_" + backend)
            ok, msg = build(src, path, backend)
            if not ok:
                cat, details = "gen-error", "%s: %s" % (backend, first_error(msg))
                break
            try:
                p = subprocess.run([path], capture_output=True, text=True, timeout=60, preexec_fn=stack_limits)
                rc, out, err = p.returncode, p.stdout, p.stderr
            except subprocess.TimeoutExpired:
                rc, out, err = "timeout", "", ""
            if lab == stack.FITS and (rc, out) != (0, want):
                cat, details = "wrong-output", "%s: exit %s, printed %r, expected %r" % (backend, rc, out[:80], want)
                break
            if lab == stack.OVERFLOW and (rc != 1 or out != "" or not err.startswith("panic: stack overflow")):
                cat, details = "no-panic", "%s: exit %s, printed %r, stderr %r" % (backend, rc, out[:80], err[:120])
                break
    return {"mode": "stack", "seed": seed, "label": lab, "category": cat, "details": details}


def minimize_actions(acts, verdict, category, work):
    """Drops whole actions while the same finding reproduces (escape, fd modes)."""
    changed = True
    while changed:
        changed = False
        for i in reversed(range(len(acts))):
            trial = acts[:i] + acts[i + 1:]
            if trial and verdict(trial, work)[0] == category:
                acts, changed = trial, True
                break
    return acts


# ---------------------------------------------------------------------------------------
# unsafe mode
# ---------------------------------------------------------------------------------------

def unsafe_verdict(prog, work):
    lab = unsafe_check.label(prog)
    src = unsafe_check.render(prog)
    ok_any = False
    for backend in ("c", "native"):
        path = os.path.join(work, "u_" + backend)
        ok, msg = build(src, path, backend)
        ok_any = ok
        if not ok:
            if "requires an `unsafe` block" not in msg:
                return "gen-error", "%s: %s" % (backend, first_error(msg)), lab, ok
            if lab == unsafe_check.ACCEPT:
                return "false-positive", "%s: %s" % (backend, first_error(msg)), lab, ok
        else:
            if lab == unsafe_check.REJECT:
                return "hole", "%s: accepted gated operation outside unsafe" % backend, lab, ok
            rc, _, err = execute(path)
            if rc != 0:
                return "runtime-fail", "%s: exit %s, stderr %r" % (backend, rc, err[:120]), lab, ok
    return None, "", lab, ok_any


def unsafe_job(args):
    seed, = args
    prog = unsafe_check.generate(seed)
    with tempfile.TemporaryDirectory() as work:
        cat, details, lab, ok = unsafe_verdict(prog, work)
    return {"mode": "unsafe", "seed": seed, "label": lab, "accepted": ok, "category": cat, "details": details}


# ---------------------------------------------------------------------------------------
# order mode

def order_verdict(stmts, work):
    src, want = order.render(stmts), order.expected(stmts)
    for backend in ("c", "native"):
        path = os.path.join(work, "o_" + backend)
        ok, msg = build(src, path, backend)
        if not ok:
            return "false-positive", "%s: %s" % (backend, first_error(msg)), "safe", False
        rc, out, err = execute(path)
        if (rc, out) != (0, want):
            return "wrong-output", "%s: exit %s, printed %r, expected %r %s" % (backend, rc, out, want, err[:120]), "safe", True
    return None, "", "safe", True


def order_job(args):
    seed, = args
    with tempfile.TemporaryDirectory() as work:
        cat, details, lab, ok = order_verdict(order.generate(seed), work)
    return {"mode": "order", "seed": seed, "label": lab, "accepted": ok, "category": cat, "details": details}


# ---------------------------------------------------------------------------------------
# flow mode

def flow_verdict(prog, work):
    want = flow.expected(prog)
    if want is None:
        return None, "", "too long", False
    src = flow.render(prog)
    for backend in ("c", "native"):
        path = os.path.join(work, "w_" + backend)
        ok, msg = build(src, path, backend)
        if not ok:
            if "shadows a name used by a pending defer" in first_error(msg): # documented, not modeled
                return None, "", "defer and names", False
            return "false-positive", "%s: %s" % (backend, first_error(msg)), "valid", False
        rc, out, err = execute(path)
        if (out, err.strip()) != (want[0], want[1] and "panic: " + want[1]) or rc != (1 if want[1] else 0):
            return "wrong-output", "%s: exit %s, printed %r %s, expected %r" % (backend, rc, out, err[:120], want), "valid", True
    return None, "", "valid", True


def flow_job(args):
    seed, = args
    with tempfile.TemporaryDirectory() as work:
        cat, details, lab, ok = flow_verdict(flow.generate(seed), work)
    return {"mode": "flow", "seed": seed, "label": lab, "accepted": ok, "category": cat, "details": details}


def flow_minimize(prog, category, work):
    again = True
    while again:
        again = False
        for less in flow.smaller(prog):
            if flow_verdict(less, work)[0] == category:
                prog, again = less, True
                break
    return prog


# ---------------------------------------------------------------------------------------
# wrong mode
# ---------------------------------------------------------------------------------------

def wrong_job(args):
    seed, = args
    with tempfile.TemporaryDirectory() as work:
        path = os.path.join(work, "wrong.oc")
        with open(path, "w", encoding="utf-8") as f:
            f.write(wrong.generate(seed))
        p = subprocess.run([OCC, "check", path], capture_output=True, text=True, cwd=ROOT, timeout=60)
    msg = p.stdout + p.stderr
    cat = "hole" if p.returncode == 0 else "crash" if p.returncode != 1 or "panic: " in msg or "error" not in msg else None
    return {"mode": "wrong", "seed": seed, "label": "wrong", "accepted": p.returncode == 0, "category": cat,
            "details": "exit %s %s" % (p.returncode, msg.strip()[-200:].replace("\n", " "))}


# ---------------------------------------------------------------------------------------
# kinds mode
# ---------------------------------------------------------------------------------------

def kinds_verdict(src, work):
    path = os.path.join(work, "kinds")
    with open(path + ".oc", "w") as f:
        f.write(src)
    p = subprocess.run([OCC, "check", path + ".oc"], capture_output=True, text=True, cwd=ROOT, timeout=60)
    msg = p.stdout + p.stderr
    if p.returncode != 0:
        crash = p.returncode != 1 or "panic: " in msg or "error" not in msg
        return "crash" if crash else None, "exit %s %s" % (p.returncode, msg.strip()[-200:]), False
    runs = []
    for backend in ("native", "c"):
        ok, msg = build(src, path + "_" + backend, backend)
        if not ok:
            return "hole", "%s: %s" % (backend, first_error(msg)), True
        runs.append(execute(path + "_" + backend))
        rc = runs[-1][0]
        if rc not in (0, 1):
            return "hole", "%s: exit %s" % (backend, rc), True
    if runs[0] != runs[1]:
        return "backend-mismatch", "native %r, C %r" % (runs[0], runs[1]), True
    return None, "", True


def check_only(mode, src, seed, wrong, wanted, known):
    """A program whose model says whether it is wrong. wanted: in every message that it may get;
    known: the category if the checker may refuse it although it is right."""
    with tempfile.TemporaryDirectory() as work:
        path = os.path.join(work, mode + ".oc")
        with open(path, "w") as f:
            f.write(src)
        try:
            p = subprocess.run([OCC, "check", path], capture_output=True, text=True, cwd=ROOT, timeout=60)
        except subprocess.TimeoutExpired:
            return {"mode": mode, "seed": seed, "label": "wrong" if wrong else "safe", "accepted": False, "category": "hang",
                    "details": "occ check did not end in 60 s", "src": src}
    msg = p.stdout + p.stderr
    cat = None
    if p.returncode == 0:
        cat = "hole" if wrong else None
    elif p.returncode != 1 or "panic: " in msg:
        cat = "crash"
    elif wanted not in msg:
        cat = "gen-error"
    elif not wrong:
        cat = known
    return {"mode": mode, "seed": seed, "label": "wrong" if wrong else "safe", "accepted": p.returncode == 0, "category": cat,
            "details": first_error(msg), "src": src}


def refs_job(args):
    src, lab, whole = refs.generate(*args)
    return check_only("refs", src, args[0], lab == refs.ESCAPE, "escapes enclosing scope",
                      "false-positive-whole-struct" if whole else "false-positive")


def copies_job(args):
    src, lab = copies.generate(*args)
    return check_only("copies", src, args[0], lab == copies.WRONG, "file descriptor", "false-positive-some-path")


def slices_job(args):
    src, lab = slices.generate(*args)
    r = check_only("slices", src, args[0], lab == slices.WRONG, "may not be changed", "false-positive-some-path")
    if r["category"] == "gen-error" and ("escapes enclosing scope" in r["details"] or "invalidated by" in r["details"]):
        r["category"] = None # refused for a reference: the other modes test that
    return r


def kinds_job(args):
    seed, = args
    with tempfile.TemporaryDirectory() as work:
        for attempt in range(100): # until one is accepted
            src = kinds.generate(seed, attempt)
            cat, details, ok = kinds_verdict(src, work)
            if cat or ok:
                break
    return {"mode": "kinds", "seed": seed, "label": "kinds", "accepted": ok, "category": cat, "details": details.replace("\n", " "), "src": src}


# ---------------------------------------------------------------------------------------
# modules mode
# ---------------------------------------------------------------------------------------

def modules_verdict(files, work):
    for path, text in modules.render(files).items():
        path = os.path.join(work, path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", newline="\n") as f:
            f.write(text)

    def occ(*args): # in the program's directory, so that messages have the paths of the model
        p = subprocess.run([OCC, *args], capture_output=True, text=True, cwd=work, timeout=60, env=dict(os.environ, OC_HOME=ROOT))
        return p.returncode, p.stdout + p.stderr

    want = modules.errors(files)
    lab = "errors" if want else "valid"
    rc, index = occ("check", "app.oc", "--symbols")
    if rc != 0:
        return "crash", "--symbols: exit %s %s" % (rc, index.strip()[-200:]), lab, False
    if want:
        rc, msg = occ("check", "app.oc")
        if rc == 0:
            return "hole", "accepted, expected %s" % sorted(want, key=str), lab, True
        got, other = modules.reported(files, msg)
        if rc != 1 or "panic: " in msg:
            return "crash", "exit %s %s" % (rc, msg.strip()[-200:]), lab, False
        if other or not modules.same_errors(want, got):
            return "wrong-errors", "missing %s, too many %s %s" % (sorted(want - got, key=str), sorted(got - want, key=str), other[:2]), lab, False
        return None, "", lab, False
    for backend in ("c", "native"):
        exe = os.path.join(work, "m_" + backend)
        rc, msg = occ("build", "app.oc", "-o", exe, "--backend", backend)
        if rc != 0:
            return "false-positive", "%s: %s" % (backend, first_error(msg)), lab, False
        rc, out, err = execute(exe)
        if (rc, out) != (0, modules.output(files)):
            return "wrong-output", "%s: exit %s, printed %r, expected %r %s" % (backend, rc, out, modules.output(files), err[:120]), lab, True
    if modules.indexed(files, index) != modules.references(files):
        return "wrong-index", "differs in %s" % sorted(modules.indexed(files, index) ^ modules.references(files)), lab, True
    return None, "", lab, True


def modules_job(args):
    seed, = args
    with tempfile.TemporaryDirectory() as work:
        cat, details, lab, ok = modules_verdict(modules.generate(seed), work)
    return {"mode": "modules", "seed": seed, "label": lab, "accepted": ok, "category": cat, "details": details}


def modules_minimize(files, category):
    again = True
    while again:
        again = False
        for less in modules.smaller(files):
            with tempfile.TemporaryDirectory() as work: # its own: no files of the larger program
                if modules_verdict(less, work)[0] == category:
                    files, again = less, True
                    break
    return modules.render(files)


# ---------------------------------------------------------------------------------------

MODES = {"lifetime": lifetime_job, "arith": arith_job, "escape": escape_job, "fd": fd_job, "taint": taint_job,
         "stored": stored_job, "stack": stack_job, "unsafe": unsafe_job, "order": order_job, "flow": flow_job, "wrong": wrong_job, "kinds": kinds_job, "modules": modules_job, "refs": refs_job, "copies": copies_job, "slices": slices_job}
# Modes whose oracle needs Linux x86_64 (ptrace and its register layout).
LINUX_ONLY = {"fd", "stack"}
ON_LINUX_X86_64 = sys.platform.startswith("linux") and os.uname().machine == "x86_64"


def main():
    global OCC
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--budget", type=int, default=2000, help="programs per mode")
    ap.add_argument("--seed", type=int, default=None, help="first seed (default: random)")
    ap.add_argument("--mode", default="all",
                    help="comma-separated modes (%s), 'both' (lifetime,arith) or 'all'" % ",".join(MODES))
    ap.add_argument("--jobs", type=int, default=min(2 if os.name == "nt" else 4, os.cpu_count() or 2))
    ap.add_argument("--out", default=os.path.join(ROOT, "fuzz-findings"))
    ap.add_argument("--occ", default=OCC)
    ap.add_argument("--minimize", type=int, default=3, help="findings to minimize per category")
    a = ap.parse_args()
    OCC = os.path.abspath(a.occ)
    seed0 = a.seed if a.seed is not None else random.randrange(1, 2**31)
    print("oC fuzz: seed %d, budget %d per mode, %d jobs" % (seed0, a.budget, a.jobs), flush=True)

    everything = [m for m in MODES if ON_LINUX_X86_64 or m not in LINUX_ONLY]
    modes = {"all": everything, "both": ["lifetime", "arith"]}.get(a.mode, a.mode.split(","))
    for m in modes:
        if m not in MODES:
            ap.error("unknown mode %r (modes: %s)" % (m, ", ".join(MODES)))
        if m in LINUX_ONLY and not ON_LINUX_X86_64:
            ap.error("mode %r needs Linux x86_64 (its oracle traces syscalls)" % m)
    jobs = []
    for m in modes:
        jobs += [(MODES[m], (seed0 + i,)) for i in range(a.budget)]
    start = time.time()
    with multiprocessing.Pool(a.jobs) as pool:
        results = pool.map(run_job, jobs, chunksize=8)

    stats = {}
    findings = [r for r in results if r["category"]]
    for r in results:
        key = (r["mode"], r.get("label", "-"), "accepted" if r.get("accepted") else ("-" if "accepted" not in r else "rejected"))
        stats[key] = stats.get(key, 0) + 1
    print("%d programs in %.1f s" % (len(results), time.time() - start))
    for key in sorted(stats):
        print("  %-9s %-12s %-9s %6d" % (key + (stats[key],)))
    by_cat = {}
    for r in findings:
        by_cat.setdefault((r["mode"], r["category"]), []).append(r)
    if not findings:
        print("no findings")
        return 0
    failed = [r for r in findings if r["category"] not in KNOWN]
    os.makedirs(a.out, exist_ok=True)
    for (mode, cat), rs in sorted(by_cat.items()):
        print("%s %s: %d (seeds %s)" % (mode, cat, len(rs), ", ".join(str(r["seed"]) for r in rs[:10])))
        for r in rs[:0 if cat in KNOWN else a.minimize]:
            with tempfile.TemporaryDirectory() as work:
                if mode == "lifetime":
                    body, _, _ = lifetime.generate(r["seed"], r["phase"])
                    src = minimize_lifetime(body, cat, work)
                elif mode == "escape":
                    src = escape.render(minimize_actions(escape.generate(r["seed"]), escape_verdict, cat, work))
                elif mode == "fd":
                    src = fdgen.render(minimize_actions(fdgen.generate(r["seed"]), fd_verdict, cat, work))
                elif mode == "taint":
                    src = taint.render(minimize_actions(taint.generate(r["seed"]), taint_verdict, cat, work))
                elif mode == "stored":
                    src = stored.render(minimize_actions(stored.generate(r["seed"]), stored_verdict, cat, work))
                elif mode == "stack":
                    fns, depth, _, _ = stack.generate(r["seed"])
                    src = stack.render(fns, depth)   # small already: one chain
                elif mode == "wrong":
                    src = wrong.generate(r["seed"])
                elif mode in ("kinds", "refs", "copies", "slices"):
                    src = r["src"]                   # small already
                elif mode == "modules":
                    src = modules_minimize(modules.generate(r["seed"]), cat)
                elif mode == "flow":
                    src = flow.render(flow_minimize(flow.generate(r["seed"]), cat, work))
                elif mode == "order":
                    src = order.render(minimize_actions(order.generate(r["seed"]), order_verdict, cat, work))
                elif mode == "unsafe":
                    prog = unsafe_check.generate(r["seed"])
                    eps = minimize_actions(prog.episodes, lambda es, w: unsafe_verdict(unsafe_check.Program(prog.helpers, es), w), cat, work)
                    src = unsafe_check.render(unsafe_check.Program(prog.helpers, eps))
                else:
                    decls, stmts = arith.generate(r["seed"])
                    src = minimize_arith(decls, stmts, cat, work)
            name = os.path.join(a.out, "%s-%s-%d.oc" % (mode, cat, r["seed"]))
            if mode == "modules":
                folder, name = name[:-3], os.path.join(name[:-3], "app.oc")
                for path, text in src.items():
                    os.makedirs(os.path.dirname(os.path.join(folder, path)), exist_ok=True)
                    with open(os.path.join(folder, path), "w") as f:
                        f.write(text)
                src = src["app.oc"]
            with open(name, "w") as f:
                f.write("// fuzz finding: %s %s, seed %d\n// %s\n%s" % (mode, cat, r["seed"], r["details"], src))
            print("  minimized: %s" % os.path.relpath(name, ROOT))
    if not failed:
        print("only known limitations (%s): not a failure" % ", ".join(sorted(KNOWN)))
        return 0
    return 1


def run_job(job):
    fn, args = job
    return fn(args)


if __name__ == "__main__":
    sys.exit(main())
