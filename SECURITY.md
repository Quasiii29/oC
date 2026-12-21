# Security Policy

oC promises memory safety: a program without `unsafe` that `occ` accepts — and every safe function in `std/` — must not read or write memory it does not own. A memory error in code without `unsafe`, or in a safe `std/` function, is a security issue, even when it looks like an ordinary compiler or library bug.

## Supported Versions

Fixes go to `main` and into the next release. Only the latest release is supported; update with `occ update` or by rebuilding from the latest commit.

## Reporting a Vulnerability

Please do not open a public issue. Report it privately instead:

1. Open the repository's [Security tab](https://github.com/Quasiii29/oC/security).
2. Click **Report a vulnerability**.

Only the maintainer and you can read the report. The fix is prepared in private, and once it is released a security advisory is published that credits you, unless you prefer otherwise.

You will get a first reply within 7 days.

## What Counts

These are security issues:

- **A check that is missing or removed:** an out-of-bounds slice access, overflow, null dereference or narrowing cast that should panic but does not, on either backend. This includes the native backend dropping a bounds or null check it wrongly believed was proven.
- **A hole in the compile-time checks:** a program `occ` accepts that uses arena or stack memory after its lifetime ends, uses a file descriptor or socket after closing it, or passes untrusted input to `system()` or a raw syscall without sanitizing it.
- **A missing `unsafe` gate:** raw pointer indexing, pointer arithmetic, integer-to-pointer casts (other than literal `(0).as(*T)`), reinterpreting or const-to-mut pointer casts, forging or mutating raw memory descriptors (`MutBytes`, `string`, `Arena`, `__Slice`), or calls to `extern fn` / `unsafe fn` accepted outside an `unsafe { ... }` block.
- **Memory errors in safe `std/` functions:** a buffer overflow, out-of-bounds read/write, or broken invariant in any non-`unsafe` function in `std/`.
- **Miscompilation that corrupts memory:** code that the C and native backends compile differently in a way that writes outside an object.

These are ordinary bugs; please open a normal issue:

- `occ` crashes, hangs or prints a wrong diagnostic on malformed source.
- A safe program is rejected (a false positive).
- Memory or descriptor errors caused by a thread that your own `unsafe` code starts through an `extern` call (for example `pthread_create`): oC programs are single-threaded, and no guarantee covers memory shared between threads.
- Behavior of code you opted into, such as `wrapping_*` arithmetic, IEEE 754 floating point without `--fp-trap`, or violated invariants inside your own `unsafe { ... }` block (unless a check that stays active inside `unsafe` — such as overflow, slice bounds, null, lifetime, descriptor, or taint checking — failed).

If you are not sure, report it privately; it can be moved to a public issue later.

## What to Include

- The `occ --version` output, the backend (`--backend c` or `--backend native`) and the platform.
- The smallest oC program that shows the problem, and the command that builds and runs it.
- What happens, and what should happen instead.
- The impact as you see it: what memory can be read or written, and by whom.
