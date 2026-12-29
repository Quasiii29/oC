# oC Programming Language

oC is a small, self-hosted systems programming language with explicit regional memory management, compile-time lifetime verification, and a choice of code generation backends.

Instead of relying on a general-purpose heap allocator (`malloc`/`free`) or a runtime garbage collector, oC uses regional arenas (`sys_mmap` / `VirtualAlloc`) and compile-time escape analysis to prevent common temporal memory bugs (use-after-free, double-free, and dangling stack pointers).

Online documentation and language specification: [https://quasiii29.github.io/oC/](https://quasiii29.github.io/oC/)

---

## Example

```oc
import "std/mem.oc";

fn main() -> i32 {
    // 1. Regional arena allocated directly from the OS kernel
    let mut arena: Arena = arena_init(4096);

    // 2. Bounds-checked byte buffer allocated from the arena
    let buf: MutBytes = arena_bytes(&mut arena, 128);
    bytes_set(buf, 0, 79); // 'O'
    bytes_set(buf, 1, 67); // 'C'

    // 3. String slices are fat pointers { ptr: *u8, len: usize } with bounds checks
    let msg: string = "Hello from oC";
    print(msg[0..5]); // prints "Hello"

    // 4. Reset zeros the memory region before resetting offset
    arena_reset(&mut arena);

    // 5. Unmaps the region from the operating system
    arena_deinit(&mut arena);
    return 0;
}
```

---

## Showcase: a Software Rasterizer

![Lines, translucent circles, a seamless hexagon and a bitmap font, drawn by the oC software rasterizer](docs/images/raster_demo.png)

Every pixel above was drawn, and the PNG file written, by about 475 lines of oC in [`examples/raster/`](examples/raster/), using nothing but oC's standard library:

- **`canvas.oc`**: a canvas is a `[]u32` slice of `0xAARRGGBB` pixels in an arena. Blending is Porter-Duff "source over" with straight alpha, in integer math rounded to nearest.
- **`draw.oc`**: Bresenham lines, rectangles, discs and triangles. Triangles follow the top-left fill rule, so a pixel on an edge shared by two triangles is drawn by exactly one of them. That is why the translucent hexagon, six triangles around its center, shows no seams.
- **`font.oc`**: a 5x8 bitmap font for printable ASCII. Each glyph is a binary literal whose digits show its shape.
- **`image.oc`**: PNG (with CRC-32 and Adler-32), BMP and PPM encoders.

What it shows about oC:

- **Safe by default, with nothing to opt out of:** every pixel access goes through a bounds-checked slice, so a drawing bug would panic instead of writing past the canvas. The drawing functions clip to the canvas, so the checks never fire.
- **Arenas instead of a heap:** the canvas and the encoded file live in one arena, freed by a single `defer arena_deinit`.
- **Same output everywhere:** the C and native backends write the same PNG byte for byte. CI builds the demo on Linux (both backends), macOS (arm64 and x86_64) and FreeBSD, and checks that each writes exactly the image above.

Draw it yourself, and run the rasterizer's pixel-level tests:

```bash
./bin/occ run examples/raster_demo.oc -- picture.png
./bin/occ run examples/test_raster.oc
```

---

## Design and Safety Model

- **Regional Arenas & Explicit Lifetime Control:** Dynamic allocations are performed against explicit arenas (`sys_mmap` / `VirtualAlloc`) with `defer` lexical cleanup hooks for leak-free scoping. There are no inline chunk headers, metadata footers, or global heap freelists.
- **Compile-Time Safety (Layers 1–3):** An AST-level validator enforces stack/arena lifetime & borrow rules (CWE-416/562), **linear file descriptor & socket lifecycle tracking** (rejecting leaks and double/use-after-close at compile time), and **static taint tracking** (blocking untrusted CLI/env/stdin/network inputs at `system()` and raw syscall path sinks until sanitized).
- **Checked Arithmetic, Slices, and `unsafe` Boundaries:** Code without `unsafe` cannot break memory safety. Integer overflow (`+`, `-`, `*`), division by zero, explicit null checks before `*p` and `p.field`, narrowing casts (`.as(T)`), and indexing on fixed arrays (`[N]T`), slices (`string`, `[]T`), and `MutBytes` are explicitly checked on both backends. Code that needs modular arithmetic (hashes, CSPRNG) opts in explicitly with `wrapping_add`, `wrapping_sub` and `wrapping_mul`. Operations the compiler cannot bounds-check — raw pointer indexing (`p[i]`), pointer arithmetic (`p + n`), integer-to-pointer casts (other than literal `(0).as(*T)` for null), reinterpreting or const-to-mut pointer casts, and calls to `extern fn` or `unsafe fn` (such as `arena_alloc`) — are compile errors outside a lexically scoped `unsafe { ... }` block, and `unsafe` disables none of the other static or runtime checks. Ordinary code uses the safe memory API (`arena_new`, `arena_slice`, `arena_bytes`, `MutBytes`, and `read_u*`/`write_u*` in `std/mem.oc`) with zero `unsafe`.
- **Floating Point:** `f32` and `f64` follow IEEE 754, so their arithmetic is the one place that does not trap (`--fp-trap` makes NaN and infinity results panic). They cannot break memory safety: a float becomes an integer only through `.as(T)`, which panics for NaN, infinity and out-of-range values, and exact `==` on floats is a compile error. Conversions that can round (`i64` to `f64`, `f64` to `f32`) must be written `.as(T)` too.
- **Modules for Large Programs:** every file is a module, and its names are private unless they are marked `pub`. `import "net/http.oc" as http;` gives an import a name, so `http.parse` and `ftp.parse` can stand side by side. All errors about names come in one run ([manual](docs/syntax.html#modules)).
- **Single-Threaded:** an oC program runs on one thread. The standard library starts no threads, and the compile-time checks and arenas assume that no other thread reads, writes, resets or closes the program's memory and file descriptors while it runs. A thread started through an `extern` call (for example `pthread_create` on the C backend), which needs `unsafe`, is outside these guarantees: nothing stops it from resetting an arena that another thread is still reading. Child processes have their own memory and are not affected.
- **Zero Required Runtime & Native Self-Hosting:** Programs compiled with `--backend native` have no dependency on libc or an external runtime library, and `occ` itself self-hosts directly to bit-identical Static PIE ELF64 (Linux) and PE32+ (Windows) binaries with no C compiler.

---

## Toolchain & Backends

The compiler (`occ`) is written in oC and provides two backends:

| Backend | Output | Use Case |
|:---|:---|:---|
| **C Backend** (`--backend c`, default) | C11 source compiled via host C compiler (`cc`, `gcc`, `clang`) | Portability across Linux, macOS, FreeBSD, and Windows. Enables full optimizer passes (`-O1`, `-O2`, `-O3`). |
| **Native Backend** (`--backend native`) | Direct machine code and object format emission | Self-contained, dependency-free binaries without an external C compiler or linker. Emits static ELF64 on Linux and PE32+ on Windows. |

### Target Selection (`--target`)

The `--target` option controls the target platform (defaults to host):

| Target | Description | Supported Backends |
|:---|:---|:---|
| `linux-x86_64` | Linux x86_64 (static ELF64) | `--backend c`, `--backend native` |
| `windows-x86_64` | Windows x86_64 (PE32+ console executable) | `--backend c`, `--backend native` |
| `macos-x86_64` | macOS x86_64 | `--backend c` |
| `macos-aarch64` | macOS Apple Silicon (ARM64) | `--backend c` |

### Platforms and What CI Checks

Every push runs these jobs (`.github/workflows/ci.yml`). A platform is supported to the extent of its row: what is not listed is not tested there.

| Platform (CI runner) | C backend | Native backend | Checked on every push |
|:---|:---|:---|:---|
| Linux x86_64, glibc (Ubuntu, latest) | yes | yes (static PIE ELF64) | Self-host fixed point; probes, parity and examples on both backends; docs examples; ELF W^X layout; PE32+ cross-compile; `occ install`; language server |
| Linux x86_64, glibc 2.35 (Ubuntu 22.04) | yes | yes | `make test`: fixed point, probes, parity and examples on both backends, docs examples, language server |
| Linux x86_64, musl (Alpine 3.20) | yes | yes | `make test`, as above |
| Windows x86_64 (MSYS2 MinGW64 GCC) | yes | yes (PE32+) | Self-host fixed point; probes and parity on both backends (Winsock error paths included); examples; native PE runtime (arenas, file I/O, `--fp-trap`, `--panic-loc`); PE header checks; `occ install`; language server |
| macOS arm64, Apple silicon (Apple clang) | yes | cross only | Probes, parity and every example on the C backend; `occ install`; PE32+ cross-compile; language server |
| macOS x86_64, Intel (Apple clang) | yes | cross only | As macOS arm64 |
| FreeBSD x86_64 (VM) | yes | cross only | Probes, parity and every example on the C backend; language server |

"Cross only": the native backend emits Linux ELF64 and Windows PE32+ from any host, but not binaries for that platform. Other BSDs and other architectures are not tested. The fuzzers (`make fuzz`) run nightly on Linux.

---

## Getting Started

### 1. Download the Repository
Clone with `git` or download and extract the repository ZIP:
```bash
git clone https://github.com/Quasiii29/oC.git
cd oC
```
*(On Windows without git: download the ZIP from GitHub and open the extracted folder in Command Prompt or PowerShell).*

### 2. Prerequisites
- **Linux / macOS / BSD:** Standard C compiler (`cc`, `gcc`, or `clang`).
- **Windows:** GCC on `PATH` via [MSYS2](https://www.msys2.org/), [w64devkit](https://github.com/skeeto/w64devkit), or WinLibs (`winget install MSYS2.MSYS2`).

### 3. Bootstrap the Compiler
The portable C source (`bootstrap/occ_bootstrap.c`) is committed in the repository so no existing `oC` installation is required. The compiler binary itself is not committed; it is always built for your machine:

On Linux, macOS, or BSD:
```bash
make        # same as: cc -O2 bootstrap/occ_bootstrap.c -o bin/occ
```

On Windows:
```cmd
gcc -O2 bootstrap\occ_bootstrap.c -o bin\occ.exe
```

### 4. Run or Build
```bash
# Run directly
./bin/occ run examples/hello.oc
./bin/occ run examples/guess.oc   # guesses a number you think of

# On Windows:
bin\occ.exe run examples\hello.oc
```

### 5. Put `occ` on your PATH (optional)
```bash
./bin/occ install

# On Windows:
bin\occ.exe install
```
- **Linux / macOS / BSD:** creates the symlink `~/.local/bin/occ` (add `~/.local/bin` to `PATH` if it is not there).
- **Windows:** appends the `bin` directory to your user `PATH` (open a new terminal afterwards).
- **NixOS / Nix:** `nix profile install .` builds and installs the flake's default package.

After that, `occ build x.oc` works from any directory. `occ check x.oc` runs every checker without building (add `--diagnostics=json` for machine-readable output; see [the man page](docs/man-occ.html#check)). `occ` locates `std/` relative to its own real location (`<prefix>/bin/occ` uses `<prefix>/std`), also when started through a symlink. To use a different standard library, set `OC_HOME` to the directory that contains `std/`.

### 6. Editor support (optional)
`occ lsp` is a language server with the compiler's diagnostics, go to definition, references, rename, hover and completion; editors start it themselves. When VS Code's `code` command is on your PATH, `occ install` also installs the oC extension for VS Code, so `.oc` files get all of this with no setup. Neovim and Geany take a small config snippet each: see [OCC-LSP(1)](docs/editors.html).

### Updating oC
To update an existing installation to the latest commit (from any directory):
```bash
occ update
```
*(Runs `git pull` in the checkout the `occ` binary lives in and rebuilds the compiler from `bootstrap/occ_bootstrap.c`).*

---

## Building and Verification

### Self-Hosting Verification

To verify that the self-hosted compiler produces a bit-for-bit identical binary across bootstrap stages:
```bash
./showcase.sh
```

`occ` is **self-hosted on both backends**:
- **C Backend:** `occ` translates its own source to C (`bootstrap/occ_bootstrap.c`) and the host C compiler produces bit-identical bootstrap stages.
- **Native Backend (Zero C Compiler):** `occ build compiler/main.oc -o build/occ_native --backend native` compiles `occ` directly into standalone W^X Static PIE ELF64 (Linux `x86_64`) or PE32+ (Windows `x86_64`) executables (`>32B` structs via `__sret`/pointer pass and pure-integer 0-ULP IEEE-754 float parsing via `std/sys/float_bits.oc`), reaching bit-identical fixed points without `cc`/`gcc`/`clang`:
```bash
# C-backend bootstrap fixed point + probes
./showcase.sh

# Pure native zero-C self-hosting fixed point (Linux Static PIE ELF64)
./bin/occ build compiler/main.oc -o build/occ_lin_s1 --backend native
./build/occ_lin_s1 build compiler/main.oc -o build/occ_lin_s2 --backend native
cmp build/occ_lin_s1 build/occ_lin_s2
```

This runs:
1. Stage 2 and Stage 3 self-compilation and asserts binary equality (`cmp Stage 2 == Stage 3`).
2. Standalone static ELF generation and execution on `--backend native`.
3. Standard library functional test suite.
4. Compile-time exploit rejection suite and dual-backend runtime trap probes.

### Fuzzing

`make fuzz` (`tools/fuzz/run.py`, Python 3) checks the compiler against generated programs whose correct answer is known:

- **Arena lifetimes:** random programs with arenas, helpers that allocate or reset, structs, arrays, branches and loops. Each is also run abstractly, so the fuzzer knows whether it is safe. An accepted unsafe program is a soundness hole; a rejected safe one a false positive. Every accepted program then runs with `--arena-poison` (memory given up by an arena faults when touched) on both backends and must print exactly the predicted output.
- **Stored arena memory (`stored`):** random functions that allocate from an arena of their own and from one of their caller, link nodes, keep pointers in variables, structs and tables, and hand them to helpers that store them. The model runs the statements on objects and knows whether the caller can reach memory of the freed arena at the end, and what the program prints.
- **Backend differential:** random integer, float, shift, cast, `wrapping_*`, `MIN / -1`, enum-cast and string-escape expressions, and calls passing arrays as slices (`[]T`), by value (`[N]T`) and by pointer (`*[N]T`); the C and native backends must agree on output, panics and exit status. The lifetime mode also passes arrays of arena strings to functions in those three ways.
- **Evaluation order (`order`):** random expressions and assignments whose calls print, change variables or fail, among `try`, `catch`, slices, indexes, arrays passed by value and conditions. A model of the rules says what each program prints, and both backends must print it.
- **Control flow (`flow`):** random functions with nested loops, `match`, `defer`, early returns, `try` and `catch`, names declared again in inner blocks, generics and panics. An interpreter says what each program prints, and both backends must print it.
- **Wrong programs (`wrong`):** a name that does not exist, put somewhere into a program from `tests/parity` or `examples`. The compiler must reject every one of them.
- **Kinds of values (`kinds`):** every operation on every kind of value (numbers, strings, slices, arrays, structs, pointers, enums, error unions), from variables, calls, fields and pointers. Most of these programs are wrong. What the compiler accepts without `unsafe` must build on both backends, end without a crash and print the same.
- **Programs of several files (`modules`):** random programs whose files declare the same few names, public or private, and import each other with and without a name. A model of the rules says which names each file sees: which errors the compiler must report, what the program prints on both backends, and where an editor must find each declaration.
- **Read-only slices (`slices`):** random functions that copy slices of a constant array and of one that may be changed through variables, structs, arrays and pointers, in branches and loops, and write through one of them. An interpreter follows every state and says whether that write can reach the constant array.
- **Static safety checkers (`escape`, `fd`, `taint`, `stack`, `unsafe`):** random programs testing stack-pointer escapes, linear file-descriptor lifecycles (with a Linux `ptrace` oracle), taint propagation to sinks, call-stack depth, and `unsafe` gating (including safe/unsafe raw-memory descriptor checks) across both backends.

Findings are minimized to a few lines; fixed ones live in `tests/fuzz_regressions/` and run on every build. A nightly CI job runs 10,000 programs per mode with a fresh seed.

What it found so far: four validator holes (a pointer refreshed in only one branch of an `if`, or in a loop that may not run, counted as valid afterwards; an array holding pointers from two arenas ignored the second; a view returned by a function, such as `trim(s)`, was not tied to its argument's arena), two false positives, and on the differential side integer rules that differed between backends (literal types, mixed widths, shifts, silent truncation on assignment), plus an undefined variable the native backend accepted. All are fixed. On 12,000 programs after the fixes (seed 777000, with the array, slice, `MIN / -1`, enum-cast and string-library shapes): no holes, no backend differences, no faults; the only false positives are the documented one (an array or struct is tracked as a whole, so after one of its arenas is reset no element can be read): 45 of 2,488 safe programs, 1.8%.

### Compiling Programs

```bash
# Build with optimizing C backend
./bin/occ build examples/hello.oc -o hello -O2

# Run directly
./bin/occ run examples/hello.oc

# Build a standalone static Linux ELF64 directly (no C compiler or linker needed)
./bin/occ build examples/hello.oc -o hello --backend native

# Cross-compile a standalone Windows PE32+ executable
./bin/occ build examples/hello.oc -o hello --backend native --target windows-x86_64
```

---

## Performance Characteristics

Measured 2026-12-24 with `benchmarks/run_benchmarks.sh` and oC 1.2.0: Intel(R) Xeon(R) Processor @ 2.10GHz, Linux x86_64, gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0. Best of 30 runs, wall-clock time; all three binaries of a row print the same checksum.

| Workload | C (`gcc -O2`) | oC, C backend (`-O2`) | oC, native backend | What is compared |
|:---|---:|---:|---:|:---|
| 12.8M allocations + scrub on release | 267 ms | 43 ms | 116 ms | Different allocators: oC bump arena (`sys_mmap`, one reset) vs C per-object `malloc` + `memset` + `free` |
| 25M wire frames parsed + FNV-1a | 89 ms | 97 ms | 180 ms | Same algorithm: bounds-checked fat slices vs unchecked C pointers |
| `fib(38)` (78.1M calls) + 200K Collatz chains | 77 ms | 180 ms | 256 ms | Same algorithm: overflow-checked arithmetic vs wrapping C arithmetic |
| Hello-world binary size | 15960 B | 16592 B | 20784 B | Dynamically linked (libc) for the first two; the native backend emits a static ELF with no libc |

How to read it:

- **Checked arithmetic has a real cost on call-heavy code.** In the `fib` row the C backend is about 2.3x slower than plain C. Without overflow checks, `gcc -O2` reassociates `fib(n-1) + fib(n-2)` and turns one of the two recursive calls into a loop. With a checked `+` it cannot, because an overflow in an intermediate sum would have to trap at the same point, so the full double recursion stays.
- **The allocation row compares allocation strategies, not code generation.** A bump arena that is scrubbed and reset once is much cheaper than one `malloc` + `memset` + `free` per object; C code using an arena would be just as fast.
- **Bounds-checked slices cost roughly 10%** on the packet-parsing workload.
- **The native backend trades speed for having no dependencies.** It needs no C compiler, linker or libc. It is 1.4-2.7x slower than the C backend on these loops: `gcc -O2` optimizes across whole functions and loops, which the native backend does not. Use it for self-contained binaries, and the C backend for speed.

### The Native Backend

The native backend writes x86-64 machine code itself, in one pass over each function. It does not do the global register allocation, instruction scheduling or vectorization that make `gcc -O2` fast. What it does optimize:

- **Registers:** up to four integer, bool or pointer locals per function live in callee-saved registers, six in a function that calls nothing. The most used ones get them, with uses inside loops counting more.
- **Inlining:** small functions without loops are compiled into their callers. A struct passed as `&mut s` to an inlined function is then accessed in place.
- **Operands:** literals, constants, null pointer casts (`(0).as(*T)`), register locals and fields of struct locals are used directly as instruction operands. An integer comparison in a condition compiles to one compare and jump, and string and slice arguments go straight into argument registers.
- **Constant divisors:** `x / 2^k` and `x % 2^k` compile to a shift or a mask (for signed values, rounding toward zero as `idiv` does), and any other non-zero constant divisor skips the division-by-zero test.
- **Checks that cannot fail:** a cast or a store into an integer type that holds every value of the source type (`u8` into `u32`, `i16` into `i64`) has no range check. A slice with constant bounds (`frame[0..14]`) is checked only against the length.
- **Checks the code has just proven:** inside `while i < s.len`, `s[i]` is not bounds-checked again until `i` or `s` changes. After `p != (0).as(*T)` was found true, `p.f` is not null-checked again until `p` changes. Every other overflow, bounds and null check stays, and the probe suite tests the cases where they must.
- **Loops** test their condition at the bottom, with their body aligned to 16 bytes.

The native backend across releases, all measured in turn on the same machine on 2026-12-24, best of 34 runs (5 for the slowest cell):

| Workload | v1.0.8 | v1.0.10 | v1.1.3 | v1.1.4 | v1.2.0 |
|:---|---:|---:|---:|---:|---:|
| 12.8M allocations + scrub on release | 3842 ms | 283 ms | 284 ms | 139 ms | 111 ms |
| 25M wire frames parsed + FNV-1a | 331 ms | 219 ms | 242 ms | 177 ms | 178 ms |
| `fib(38)` (78.1M calls) + 200K Collatz chains | 385 ms | 341 ms | 352 ms | 254 ms | 252 ms |

Not all of this comes from code generation:

- **The allocation row:** in v1.0.10, arenas were zeroed 8 bytes at a time instead of one. In v1.1.4, `arena_scrub` calls the `sys_memzero` runtime builtin: `memset` on the C backend, `rep stosb` on the native one. Both changes are in the standard library and the runtime.
- **Compile time:** a natively built `occ` checks the v1.0.8 compiler's source in 1223 ms (v1.0.8) and 325 ms (v1.0.10), partly because compile time became linear in the program's size in v1.0.9 (measured 2026-12-17; v1.1 rejects that source, written before `unsafe` blocks). On the v1.1.3 compiler's source it takes 433 ms with v1.1.3 and 427 ms with v1.1.4: the compiler's own code has little constant division or slicing.
- **Large programs:** a natively built v1.2.0 checks generated programs of 150,000 lines (100 files, 19,000 functions, as many structs and generics, or the same names in every file) in 1.0 to 1.6 s and builds them in under 3 s. The compiler that `make` builds with gcc checks them in 0.5 to 0.8 s (best of 7 to 11 runs, 2026-12-24). The rules for private names cost 2 to 11% of that time compared to v1.1.11. v1.1.8 stopped at 512 structs or 1,024 generic instances and, with these limits raised, needed 31 to 38 s for the check alone. The C backend compiles more than 64 KB of source in four parts at once unless it optimizes: 50,000 lines take 5 s instead of 27 s on four processors.

Timings depend on the machine and the compiler version: run `./benchmarks/run_benchmarks.sh` to reproduce them. The script prints this table.

---

## Repository Structure

- `compiler/` - Compiler source code (lexer, parser, escape validator, symbol/LSP index, C codegen, ELF/PE emitter, CLI driver).
- `std/` - Standard library modules (`mem.oc`, `fs.oc`, `io.oc`, `net.oc`, `math.oc`, `os.oc`, `rand.oc`, `fmt.oc`, `str.oc`, and native runtimes in `std/sys/`).
- `examples/` - Example programs demonstrating arenas, slices, network sockets, and file I/O; `examples/raster/` is the software rasterizer from the showcase above.
- `tests/` - Probe test suite, exploit rejection cases and fuzzer regressions.
- `tools/fuzz/` - Program generators and the fuzzer driver (`make fuzz`).
- `docs/` - HTML documentation and manual pages hosted on GitHub Pages.
- `bootstrap/` - Single-file portable C source for bootstrapping on new machines.

---

## License

Dual-licensed under either the [MIT License](LICENSE-MIT) or the [Apache License (Version 2.0)](LICENSE-APACHE) at your option.
