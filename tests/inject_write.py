#!/usr/bin/env python3
"""Runs a program with its Nth write(2) failed with EINTR or cut to one byte, and prints its stdout.

usage: inject_write.py PROGRAM N eintr|short

eintr: the call is skipped and returns -EINTR, as `strace -e inject=write:error=EINTR:when=N` does.
short: the call is made with a count of 1, so it writes one byte and returns 1 (a short write);
       the count register is restored afterwards, as the kernel leaves it.
print must retry and finish the line either way (#139). Linux x86_64 only (ptrace, user_regs_struct).
Exits 2 if the program made fewer than N writes. The program's output must fit in a pipe (64 KiB): it is read
after the program exits.
"""
import ctypes, os, sys

prog, want, mode = sys.argv[1], int(sys.argv[2]), sys.argv[3]
libc = ctypes.CDLL(None, use_errno=True)
libc.ptrace.argtypes = [ctypes.c_long, ctypes.c_long, ctypes.c_void_p, ctypes.c_void_p]
TRACEME, GETREGS, SETREGS, SYSCALL = 0, 12, 13, 24
RAX, RDX, ORIG_RAX = 10, 12, 15
Regs = ctypes.c_ulonglong * 27

r, w = os.pipe()
pid = os.fork()
if pid == 0:
    os.dup2(w, 1)
    libc.ptrace(TRACEME, 0, None, None)
    os.execv(prog, [prog])
os.close(w)
os.waitpid(pid, 0)  # stopped at exec
entry, seen, skipped, injected, count = True, 0, False, False, None
while True:
    libc.ptrace(SYSCALL, pid, None, None)
    _, st = os.waitpid(pid, 0)
    if os.WIFEXITED(st) or os.WIFSIGNALED(st):
        break
    regs = Regs()
    libc.ptrace(GETREGS, pid, None, ctypes.byref(regs))
    if entry and regs[ORIG_RAX] == 1:
        seen += 1
        if seen == want:
            injected = True
            if mode == "eintr":
                regs[ORIG_RAX] = (1 << 64) - 1  # no such syscall: the kernel skips it
                skipped = True
            elif regs[RDX] > 1:
                count = regs[RDX]
                regs[RDX] = 1
            libc.ptrace(SETREGS, pid, None, ctypes.byref(regs))
    elif not entry and skipped:
        regs[RAX] = (1 << 64) - 4  # -EINTR
        libc.ptrace(SETREGS, pid, None, ctypes.byref(regs))
        skipped = False
    elif not entry and count is not None:
        regs[RDX] = count
        libc.ptrace(SETREGS, pid, None, ctypes.byref(regs))
        count = None
    entry = not entry

out = b""
while True:
    chunk = os.read(r, 65536)
    if not chunk:
        break
    out += chunk
sys.stdout.buffer.write(out)
sys.exit(0 if injected else 2)
