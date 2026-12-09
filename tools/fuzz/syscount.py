#!/usr/bin/env python3
"""Counts a program's descriptor syscalls under ptrace (Linux x86_64): the fd fuzzer's oracle.

  syscount.py PROGRAM   ->  prints "opened N closed M badclose K exit E" and exits 0

opened: open, openat, socket, accept, accept4 that returned a descriptor; closed: close that
returned 0; badclose: close that failed (a descriptor closed twice, or never opened). A
program that balances its descriptors has opened == closed and badclose == 0 at exit.
Independent of the checker: it sees what the program does, not what the source says.
"""
import ctypes
import os
import sys

OPENS = {2, 257, 41, 43, 288}   # open, openat, socket, accept, accept4
CLOSE = 3
TRACEME, GETREGS, SYSCALL, KILL = 0, 12, 24, 8
RAX, ORIG_RAX = 10, 15


def count(prog):
    libc = ctypes.CDLL(None, use_errno=True)
    libc.ptrace.argtypes = [ctypes.c_long, ctypes.c_long, ctypes.c_void_p, ctypes.c_void_p]
    regs_t = ctypes.c_ulonglong * 27
    devnull = os.open(os.devnull, os.O_RDWR)
    pid = os.fork()
    if pid == 0:
        os.dup2(devnull, 0)
        os.dup2(devnull, 1)
        os.dup2(devnull, 2)
        libc.ptrace(TRACEME, 0, None, None)
        os.execv(prog, [prog])
    os.close(devnull)
    os.waitpid(pid, 0)  # stopped at exec
    opened = closed = bad = 0
    entry = True
    steps = 0
    status = 0
    while True:
        libc.ptrace(SYSCALL, pid, None, None)
        _, status = os.waitpid(pid, 0)
        if os.WIFEXITED(status) or os.WIFSIGNALED(status):
            break
        steps += 1
        if steps > 200000:          # a runaway program: stop it
            libc.ptrace(KILL, pid, None, None)
            os.waitpid(pid, 0)
            return opened, closed, bad, "timeout"
        if not entry:
            regs = regs_t()
            libc.ptrace(GETREGS, pid, None, ctypes.byref(regs))
            nr, ret = regs[ORIG_RAX], ctypes.c_longlong(regs[RAX]).value
            if nr in OPENS and ret >= 0:
                opened += 1
            elif nr == CLOSE:
                if ret == 0:
                    closed += 1
                else:
                    bad += 1
        entry = not entry
    code = os.WEXITSTATUS(status) if os.WIFEXITED(status) else 128 + os.WTERMSIG(status)
    return opened, closed, bad, code


if __name__ == "__main__":
    o, c, b, e = count(sys.argv[1])
    print("opened %d closed %d badclose %d exit %s" % (o, c, b, e))
