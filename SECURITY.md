# Security Policy

oC promises memory safety: a program that `occ` accepts must not read or write memory it does not own. A bug that breaks that promise is a security issue, even when it looks like an ordinary compiler bug.

## Supported Versions

Fixes go to `main` and into the next release. Only the latest release is supported; update with `./bin/occ install` or by rebuilding from the latest commit.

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
- **Memory errors in the standard library** (`std/`), such as a buffer overflow in a parser or a path function.
- **Miscompilation that corrupts memory:** code that the C and native backends compile differently in a way that writes outside an object.

These are ordinary bugs; please open a normal issue:

- `occ` crashes, hangs or prints a wrong diagnostic on malformed source.
- A safe program is rejected (a false positive).
- Behavior of code you opted into, such as `wrapping_*` arithmetic or IEEE 754 floating point without `--fp-trap`.

If you are not sure, report it privately; it can be moved to a public issue later.

## What to Include

- The `occ --version` output, the backend (`--backend c` or `--backend native`) and the platform.
- The smallest oC program that shows the problem, and the command that builds and runs it.
- What happens, and what should happen instead.
- The impact as you see it: what memory can be read or written, and by whom.
