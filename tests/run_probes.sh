#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OCC="${OCC:-$ROOT/bin/occ}"

# A compiler that cannot even start must not be mistaken for a compiler that rejects programs.
if ! "$OCC" --version >/dev/null 2>&1; then
  echo "error: $OCC is missing or does not run on this machine." >&2
  echo "       Build it first:  make   (or: cc -O2 bootstrap/occ_bootstrap.c -o bin/occ)" >&2
  exit 1
fi

source "$ROOT/tests/probe_lists.sh"

PASS=0
TOTAL=0

echo "=== CLI: help and unknown options ==="
for flag in --help -h help; do
  TOTAL=$((TOTAL + 1))
  # Output and status first, then the match: `occ | grep -q` under pipefail failed whenever
  # grep exited at its match before occ finished writing (SIGPIPE, status 141).
  rc=0
  out="$("$OCC" "$flag" 2>&1)" || rc=$?
  if [ "$rc" = 0 ] && grep -q "^Usage: occ" <<<"$out"; then
    echo "  [PASS] occ $flag prints usage and exits 0"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] occ $flag did not print usage with exit code 0"
    exit 1
  fi
done
TOTAL=$((TOTAL + 1))
if "$OCC" build --no-such-option >/dev/null 2>&1; then
  echo "  [FAIL] occ accepted an unknown option"
  exit 1
else
  echo "  [PASS] unknown option rejected"
  PASS=$((PASS + 1))
fi

echo "=== Source files saved with a UTF-8 byte order mark (Windows editors, PowerShell 5.1) ==="
WORK="$(mktemp -d)"
# EF BB BF at the start of a file is not source: it was reported as three unexpected characters.
printf '\357\273\277import "lib.oc";\nfn main() {\n    print(twice(21));\n}\n' > "$WORK/main.oc"
printf '\357\273\277// a module saved with a BOM too\npub fn twice(x: i64) -> i64 { return x * 2; }\n' > "$WORK/lib.oc"
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  got="$("$OCC" run "$WORK/main.oc" --backend "$backend" 2>&1 || true)"
  if [ "$got" = "42" ]; then
    echo "  [PASS] a file and its import, both with a BOM, build and run ($backend)"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] a file and its import with a BOM ($backend) printed: $got"
    exit 1
  fi
done
TOTAL=$((TOTAL + 1))
printf '\357\273\277fn main() {\n    let x: i64 = 1;\n    x = 2;\n}\n' > "$WORK/err.oc"
got="$("$OCC" check "$WORK/err.oc" 2>&1 || true)"
from_stdin="$(cat "$WORK/err.oc" | "$OCC" check - --assume-path "$WORK/err.oc" 2>&1 || true)"
if [ "$got" = "$WORK/err.oc:3:7: security error: cannot assign to immutable variable" ] && [ "$from_stdin" = "$got" ]; then
  echo "  [PASS] errors in a file with a BOM keep their line and column, also from stdin"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] a file with a BOM: occ check printed: $got / from stdin: $from_stdin"
  exit 1
fi
rm -rf "$WORK"

echo "=== CLI: an output that is one of the source files is refused (#255) ==="
WORK="$(mktemp -d)"
printf 'import "lib.oc";\nfn main() { print(twice(21)); }\n' > "$WORK/prog.oc"
printf 'pub fn twice(x: i64) -> i64 { return x * 2; }\n' > "$WORK/lib.oc"
mkdir "$WORK/sub"
ln -s ../lib.oc "$WORK/sub/link"
cp "$WORK/prog.oc" "$WORK/prog.keep"
cp "$WORK/lib.oc" "$WORK/lib.keep"
for args in "-o prog.oc" "-o ./sub/../prog.oc --backend native" "-o $WORK/lib.oc" "-o sub/link" "-o out --emit-c prog.oc"; do
  TOTAL=$((TOTAL + 1))
  rc=0
  # shellcheck disable=SC2086  # several arguments
  got="$(cd "$WORK" && "$OCC" build prog.oc $args 2>&1)" || rc=$?
  if [ "$rc" = 1 ] && grep -q "is a source file of this program" <<<"$got" && cmp -s "$WORK/prog.oc" "$WORK/prog.keep" && cmp -s "$WORK/lib.oc" "$WORK/lib.keep"; then
    echo "  [PASS] occ build prog.oc ${args/$WORK/...} leaves the source alone"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] occ build prog.oc $args: exit $rc, printed: $got"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== CLI: an option without its value, or one that has no effect, is an error (#256) ==="
WORK="$(mktemp -d)"
printf 'fn main() { print(1); }\n' > "$WORK/prog.oc"
while IFS='|' read -r args want; do
  TOTAL=$((TOTAL + 1))
  rc=0
  # shellcheck disable=SC2086  # several arguments
  got="$(cd "$WORK" && "$OCC" $args 2>&1)" || rc=$?
  if [ "$rc" = 1 ] && [ "$(head -1 <<<"$got")" = "error: $want" ] && [ "$(ls "$WORK")" = prog.oc ]; then
    echo "  [PASS] occ $args: $want"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] occ $args: exit $rc, files $(ls "$WORK" | tr '\n' ' '), printed: $got"
    exit 1
  fi
done <<'EOF2'
build prog.oc --backend nativ|unknown --backend 'nativ' (expected c or native)
build prog.oc --backend|--backend requires a value
build prog.oc -o|-o requires a value
build prog.oc -o --backend native|-o requires a value
build prog.oc --emit-c|--emit-c requires a value
build prog.oc -l|-l takes the name of a library, such as -l m or -l gdi32, not ''
build prog.oc -l -O2|-l takes the name of a library, such as -l m or -l gdi32, not '-O2'
build prog.oc -l a;b|-l takes the name of a library, such as -l m or -l gdi32, not 'a;b'
build prog.oc -l[ab]|-l takes the name of a library, such as -l m or -l gdi32, not '[ab]'
build prog.oc -l../evil|-l takes the name of a library, such as -l m or -l gdi32, not '../evil'
build prog.oc -l m --backend native|-l and --no-console need --backend c: the native backend links no libraries
build prog.oc -o prog --emit-c missing/x.c|cannot write 'missing/x.c'
build prog.oc -o prog --backend native --emit-c x.c|--emit-c writes the C code of --backend c; the native backend makes none
build prog.oc --backend native -o missing/prog|cannot write 'missing/prog'
check prog.oc other.oc|two input files, 'prog.oc' and 'other.oc': occ takes the file with main and finds the others by their imports
check prog.oc - --assume-path x.oc|two input files, 'prog.oc' and '-': occ takes the file with main and finds the others by their imports
EOF2
rm -rf "$WORK"

echo "=== Standard input that cannot be read is not the end of the input (#257) ==="
WORK="$(mktemp -d)"
cat > "$WORK/in.oc" <<'OC'
import "std/mem.oc";
import "std/io.oc";
fn name(e: StdinError) -> string {
    match e { ReadFailed => { return "ReadFailed"; } Eof => { return "Eof"; } _ => { return "other"; } }
}
fn main() {
    let mut a: Arena = arena_init(4096);
    match stdin_line(&mut a) { Ok(l) => print(l), Err(e) => print(name(e)), }
    match stdin_i64() { Ok(n) => print(n), Err(e) => print(name(e)), }
}
OC
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$WORK/in.oc" -o "$WORK/in" --backend "$backend"
  got="$("$WORK/in" < / | tr '\n' ' ')$(printf 'ab\n12' | "$WORK/in" | tr '\n' ' ')$("$WORK/in" < /dev/null | tr '\n' ' ')"
  if [ "$got" = "ReadFailed ReadFailed ab 12 Eof Eof " ]; then
    echo "  [PASS] stdin_line and stdin_i64 ($backend): $got"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] stdin_line and stdin_i64 ($backend) printed: $got"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== CLI: occ run forwards the arguments after -- to the program ==="
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  got="$("$OCC" run "$ROOT/tests/cli/run_args.oc" --backend "$backend" -- 2 x --flag=y | tr '\n' ' ')"
  if [ "$got" = "4 2 x --flag=y " ]; then
    echo "  [PASS] occ run ($backend) -- 2 x --flag=y"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] occ run ($backend) -- 2 x --flag=y printed: $got"
    exit 1
  fi
done
TOTAL=$((TOTAL + 1))
if "$OCC" run "$ROOT/tests/cli/run_args.oc" -- 'a;b' >/dev/null 2>&1; then
  echo "  [FAIL] occ run passed an argument with a shell character"
  exit 1
else
  echo "  [PASS] occ run refuses an argument with a shell character"
  PASS=$((PASS + 1))
fi

echo "=== CLI: occ check (front end and checkers, no code) ==="
WORK="$(mktemp -d)"
printf 'fn main() {\n    let x: i32 = 1;\n    print(x);\n}\n' > "$WORK/good.oc"
printf 'fn main() {\n    let x: i32 = 1;\n    print(y);\n}\n' > "$WORK/bad.oc"
printf 'pub fn twice(a: i32) -> i32 { return a * 2; }\n' > "$WORK/lib.oc"
printf 'import "lib.oc";\nfn main() {\n    print(twice(2));\n    print(z);\n}\n' > "$WORK/app.oc"
# check_case <name> <expected status> <expected output> <command...>
check_case() {
  local name="$1" want_rc="$2" want="$3"
  shift 3
  TOTAL=$((TOTAL + 1))
  local got rc=0
  got="$("$@" 2>&1)" || rc=$?
  if [ "$rc" = "$want_rc" ] && [ "$got" = "$want" ]; then
    echo "  [PASS] $name"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $name: exit $rc (want $want_rc), output:"
    printf '%s\n' "$got"
    exit 1
  fi
}
for backend in c native; do
  check_case "accepted program ($backend): exit 0, no output, no files" 0 "" "$OCC" check "$WORK/good.oc" --backend "$backend"
  check_case "a module without main (a library) is accepted ($backend)" 0 "" "$OCC" check "$WORK/lib.oc" --backend "$backend"
done
check_case "rejected program: file:line:col diagnostic, exit 1" 1 "$WORK/bad.oc:3:11: error: undefined variable 'y'" "$OCC" check "$WORK/bad.oc"
check_case "stdin with --assume-path: reported as that file" 1 "src/app.oc:3:11: error: undefined variable 'y'" sh -c '"$1" check - --assume-path src/app.oc < "$2"' sh "$OCC" "$WORK/bad.oc"
check_case "stdin without --assume-path is refused" 1 "error: occ check - reads the source from stdin and needs --assume-path <file.oc>: the name it is reported and resolved as" sh -c '"$1" check - < "$2"' sh "$OCC" "$WORK/bad.oc"
printf 'fn main() {\n    print(1);\n}\nfn broken( {\n' > "$WORK/cascade.oc"
check_case "one parse error per place, not the cascade recovering from it makes" 1 "$WORK/cascade.oc:4:12: parse error: unexpected '{'
compilation aborted due to parse errors" "$OCC" check "$WORK/cascade.oc"
check_case "imports resolve from the --assume-path directory" 1 "$WORK/app.oc:4:11: error: undefined variable 'z'" sh -c 'cd / && "$1" check - --assume-path "$2" < "$2"' sh "$OCC" "$WORK/app.oc"
if [ "$(ls "$WORK" | tr '\n' ' ')" != "app.oc bad.oc cascade.oc good.oc lib.oc " ]; then
  echo "  [FAIL] occ check left files behind: $(ls "$WORK")"
  exit 1
fi
# --diagnostics=json: one array, parsed by a real JSON parser.
TOTAL=$((TOTAL + 1))
rc=0
json="$("$OCC" check "$WORK/app.oc" --diagnostics=json)" || rc=$?
if [ "$rc" = 1 ] && printf '%s' "$json" | python3 -c '
import json, sys
d = json.load(sys.stdin)
assert len(d) == 1, d
e = d[0]
assert e["file"] == sys.argv[1] and e["line"] == 4 and e["column"] == 11, e
assert e["severity"] == "error" and e["kind"] == "error", e
assert e["message"] == "undefined variable '"'"'z'"'"'", e
assert e["code"].startswith("OC") and len(e["code"]) == 10, e
' "$WORK/app.oc" && [ "$("$OCC" check "$WORK/good.oc" --diagnostics=json | tr -d '\n')" = "[]" ]; then
  echo "  [PASS] --diagnostics=json: file, line, column, severity, kind, code, message; [] when accepted"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] --diagnostics=json (exit $rc):"
  printf '%s\n' "$json"
  exit 1
fi
# Errors about the command line itself are JSON too (line 0: not about a place in the source).
TOTAL=$((TOTAL + 1))
if { "$OCC" check "$WORK/good.oc" --target nope --diagnostics=json || true; } | python3 -c '
import json, sys
d = json.load(sys.stdin)
assert len(d) == 1 and d[0]["line"] == 0 and "nope" in d[0]["message"], d
'; then
  echo "  [PASS] --diagnostics=json: a command-line error is a JSON diagnostic at line 0"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] --diagnostics=json printed something that is not one JSON diagnostic for --target nope"
  exit 1
fi
# Characters outside ASCII: one error each, and always UTF-8 (#280).
TOTAL=$((TOTAL + 1))
if python3 - "$OCC" "$WORK/chars.oc" <<'PY'
import json, subprocess, sys
occ, path = sys.argv[1:]
for source, want in (("print(\u201chi\u201d);", ["straight quotes (\"), not in '\u201chi\u201d'"]),
                     ("let gr\u00f6\u00dfe: i64 = 5;", ["a name can only have", ]),
                     ("print(5 \u2212 1);", ["'\u2212' (U+2212)"]),
                     ("\u00a0\u00a0print(1\u200b);", ["(U+00A0)", "(U+00A0)", "(U+200B)"]),
                     (b"\xf6 print(1);", ["not UTF-8: 0xF6"])):
    with open(path, "wb") as f:
        f.write(b"fn main() { " + (source if isinstance(source, bytes) else source.encode()) + b" }\n")
    out = subprocess.run([occ, "check", path, "--diagnostics=json"], capture_output=True).stdout
    got = [d["message"] for d in json.loads(out.decode("utf-8")) if d["message"].startswith(("a ", "this", "text", "unexpected char"))]
    if len(got) != len(want) or not all(w in g for w, g in zip(want, got)):
        sys.exit("%r: %r" % (source, got))
PY
then
  echo "  [PASS] a character outside ASCII is one diagnostic, in valid UTF-8"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] diagnostics for characters outside ASCII"
  exit 1
fi
# The code is stable: the same diagnostic about another name has the same code; a CWE is its code.
TOTAL=$((TOTAL + 1))
code_of() { { "$OCC" check "$1" --diagnostics=json || true; } | python3 -c 'import json, sys; print(json.load(sys.stdin)[0]["code"])'; }
printf 'extern fn sys_open(path: *u8, flags: i32, mode: u32) -> i32;\nfn main() {\n    unsafe {\n        let fd: i32 = sys_open("x".ptr, 0, 0);\n        print(fd);\n    }\n}\n' > "$WORK/leak.oc"
if [ "$(code_of "$WORK/bad.oc")" = "$(code_of "$WORK/app.oc")" ] && [ "$(code_of "$WORK/leak.oc")" = "CWE-775" ]; then
  echo "  [PASS] diagnostic codes: one per kind of diagnostic, CWE-775 for a descriptor leak"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] diagnostic codes: $(code_of "$WORK/bad.oc") $(code_of "$WORK/app.oc") $(code_of "$WORK/leak.oc")"
  exit 1
fi
rm -rf "$WORK"

for how in "" --occ-lsp; do # the server itself, then started as editors start it (occ lsp)
  echo "=== Language server (tools/lsp/occ_lsp.py) driven by a scripted client${how:+ (started by occ lsp)} ==="
  lsp_log="$(mktemp)"
  if python3 "$ROOT/tests/test_lsp.py" "$OCC" $how | tee "$lsp_log"; then
    n="$(grep -c '\[PASS\]' "$lsp_log")"
    TOTAL=$((TOTAL + n))
    PASS=$((PASS + n))
    rm -f "$lsp_log"
  else
    rm -f "$lsp_log"
    exit 1
  fi
done

echo "=== Install layout: occ by name, through a symlink, from another directory ==="
TOTAL=$((TOTAL + 1))
WORK="$(mktemp -d)"
ln -s "$OCC" "$WORK/occ"
printf 'import "std/mem.oc";\nfn main() {\n    let mut a: Arena = arena_init(4096);\n    arena_deinit(&mut a);\n    print("std ok");\n}\n' > "$WORK/t.oc"
if [ "$(cd "$WORK" && PATH="$WORK:$PATH" occ run t.oc)" = "std ok" ]; then
  echo "  [PASS] std/ is found relative to the real executable, not argv[0]"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] 'occ run' by name from another directory could not import std/mem.oc"
  exit 1
fi
rm -rf "$WORK"

echo "=== occ install: links occ, and installs the VS Code extension when 'code' is on PATH ==="
TOTAL=$((TOTAL + 1))
WORK="$(mktemp -d)"
mkdir -p "$WORK/home" "$WORK/fakebin"
# A stand-in for VS Code's CLI: it records the call and checks the package it is given.
cat > "$WORK/fakebin/code" <<'EOF'
#!/bin/sh
echo "code $*" >> "$CODE_LOG"
python3 -c 'import sys, zipfile, json; z = zipfile.ZipFile(sys.argv[1]); p = json.loads(z.read("extension/package.json")); assert "extension/extension.js" in z.namelist(); print("vsix", p["publisher"] + "." + p["name"])' "$2" >> "$CODE_LOG"
EOF
chmod +x "$WORK/fakebin/code"
if CODE_LOG="$WORK/log" HOME="$WORK/home" PATH="$WORK/fakebin:$PATH" "$OCC" install >/dev/null \
   && [ -L "$WORK/home/.local/bin/occ" ] && grep -q "^code --install-extension .*oc-language.vsix --force$" "$WORK/log" \
   && grep -q "^vsix oc-lang.oc-language$" "$WORK/log"; then
  echo "  [PASS] occ install links occ and gives 'code --install-extension' a valid oC package"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] occ install with 'code' on PATH; code was called with:"
  cat "$WORK/log" 2>/dev/null
  exit 1
fi
rm -rf "$WORK"

echo "=== Many functions: the checkers and the native backend size their tables to the program ==="
WORK="$(mktemp -d)"
# 2,200 functions in two modules plus std/math.oc (the old fixed tables held 1,024 / 4,096)
python3 -c '
import sys
d = sys.argv[1]
open(d + "/m1.oc", "w").write("".join("pub fn a%d(x: i64) -> i64 { return x + %d; }\n" % (i, i) for i in range(1100)))
open(d + "/m2.oc", "w").write("import \"m1.oc\";\nimport \"std/math.oc\";\n"
    + "".join("fn b%d(x: i64) -> i64 { return a%d(x); }\n" % (i, i) for i in range(1100))
    + "fn main() {\n    print(b0(1));\n    print(b1099(1));\n}\n")
' "$WORK"
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  got="$({ "$OCC" run "$WORK/m2.oc" --backend "$backend" 2>&1 || true; } | tr '\n' ' ')"
  if [ "$got" = "1 1100 " ]; then
    echo "  [PASS] 2,200 functions in two modules build and run ($backend)"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] 2,200 functions ($backend) printed: $got"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== Many source files: each takes its own size in the compiler's arena, not 2 MiB ==="
WORK="$(mktemp -d)"
# 30 files filled the 64 MiB arena; past 128 the tables of loaded files dropped entries. A chain
# of imports is limited, since each file in it takes stack.
python3 -c '
import sys
d = sys.argv[1]
for i in range(2000):
    open(d + "/m%d.oc" % i, "w").write("pub fn f%d() -> i32 { return %d; }\n" % (i, i))
for n in (30, 2000):
    open(d + "/all%d.oc" % n, "w").write("".join("import \"m%d.oc\";\n" % i for i in range(n)) + "fn main() { print(f%d()); }\n" % (n - 1))
for i in range(1100):
    open(d + "/c%d.oc" % i, "w").write("import \"c%d.oc\";\n" % (i + 1))
open(d + "/allchain.oc", "w").write("import \"c0.oc\";\nfn main() { }\n")
' "$WORK"
for backend in c native; do
  for case in "30:29" "2000:1999" "chain:error: compiler limit: files that import one another in a chain of more than 1024"; do
    TOTAL=$((TOTAL + 1))
    got="$("$OCC" run "$WORK/all${case%%:*}.oc" --backend "$backend" 2>&1 || true)"
    if [ "$got" = "${case#*:}" ]; then
      echo "  [PASS] ${case%%:*} imported files ($backend): $got"
      PASS=$((PASS + 1))
    else
      echo "  [FAIL] ${case%%:*} imported files ($backend) printed: $got"
      exit 1
    fi
  done
done
rm -rf "$WORK"

echo "=== Imports: a module is the file it resolves to, however the import spells it ==="
WORK="$(mktemp -d)"
mkdir -p "$WORK/a" "$WORK/b" "$WORK/sub"
printf 'pub fn a_util() -> i32 { return 1; }\n' > "$WORK/a/util.oc"
printf 'pub fn b_util() -> i32 { return 2; }\n' > "$WORK/b/util.oc"
printf 'import "util.oc";\npub fn ax() -> i32 { return a_util(); }\n' > "$WORK/a/x.oc"
printf 'import "util.oc";\npub fn by() -> i32 { return b_util(); }\n' > "$WORK/b/y.oc"
# the second util.oc was taken for the first and skipped
printf 'import "a/x.oc";\nimport "b/y.oc";\nfn main() { print(ax() * 10 + by()); }\n' > "$WORK/names.oc"
# one file under four spellings was loaded four times
printf 'import "../a/util.oc";\npub fn s() -> i32 { return a_util() + 3; }\n' > "$WORK/sub/s.oc"
printf 'import "a/util.oc";\nimport "./a//util.oc";\nimport "sub/../b/../a/util";\nimport "sub/s.oc";\nfn main() { print(a_util() * 10 + s()); }\n' > "$WORK/spelling.oc"
# an absolute path to the program made its imports absolute too, except those found from the
# current directory: a/util.oc was loaded under both names
printf 'import "a/util.oc";\npub fn n() -> i32 { return a_util() + 1; }\n' > "$WORK/a/n.oc"
printf 'import "a/util.oc";\nimport "a/n.oc";\nfn main() { print(a_util() * 10 + n()); }\n' > "$WORK/absolute.oc"
printf 'import "cycle2.oc";\npub fn one() -> i32 { return 1; }\nfn main() { print(two() + 10); }\n' > "$WORK/cycle.oc"
printf 'import "./cycle.oc";\npub fn two() -> i32 { return one() + 1; }\n' > "$WORK/cycle2.oc"
# each level of an import chain took 50 KB of stack: about 150 files deep overflowed it
python3 -c '
import sys
d = sys.argv[1]
for i in range(300):
    open(d + "/d%d.oc" % i, "w").write(("import \"d%d.oc\";\n" % (i + 1) if i < 299 else "") + "pub fn h%d() -> i32 { return %d; }\n" % (i, i))
open(d + "/chain.oc", "w").write("import \"d0.oc\";\nimport \"d299.oc\";\nfn main() { print(h299()); }\n")
' "$WORK"
# a diagnostic names the file that was opened, not the first place looked in
mkdir -p "$WORK/lib"
printf 'pub fn broken() -> i32 { return "x"; }\n' > "$WORK/lib/broken.oc"
printf 'import "lib/broken.oc";\nfn main() { print(broken()); }\n' > "$WORK/sub/shown.oc"
TOTAL=$((TOTAL + 1))
got="$(cd "$WORK" && "$OCC" check sub/shown.oc 2>&1 || true)"
if [ "$got" = "lib/broken.oc:1:33: error: expected i32, got string in a return value" ]; then
  echo "  [PASS] imports: a diagnostic names the file that was opened"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] imports: a diagnostic in lib/broken.oc printed: $got"
  exit 1
fi
printf 'import "a/util.oc";\nimport "missing/../a/util.oc";\nfn main() { print(a_util()); }\n' > "$WORK/missing.oc"
cases="names:12 spelling:14 absolute:12 cycle:12 chain:299"
if [ "$(uname -s | cut -c1-5)" != "MINGW" ] && [ "$(uname -s | cut -c1-4)" != "MSYS" ]; then
  cases="$cases missing:ERROR symlink:12" # Windows removes "missing/.." itself, and needs a privilege for symlinks
  # link/../util.oc is b/util.oc, not the util.oc next to the program
  mkdir -p "$WORK/b/deep"
  ln -s b/deep "$WORK/link"
  printf 'pub fn a_util() -> i32 { return 1; }\n' > "$WORK/util.oc"
  printf 'import "util.oc";\nimport "link/../util.oc";\nfn main() { print(a_util() * 10 + b_util()); }\n' > "$WORK/symlink.oc"
fi
for case in $cases; do
  for backend in c native; do
    TOTAL=$((TOTAL + 1))
    got="$(cd "$WORK" && "$OCC" run "$WORK/${case%%:*}.oc" --backend "$backend" 2>&1 || true)"
    [ "$got" = "$WORK/missing.oc:2:8: error: failed to read file 'missing/../a/util.oc'" ] && got=ERROR
    if [ "$got" = "${case#*:}" ]; then
      echo "  [PASS] imports, ${case%%:*} ($backend): $got"
      PASS=$((PASS + 1))
    else
      echo "  [FAIL] imports, ${case%%:*} ($backend) printed: $got"
      exit 1
    fi
  done
done
rm -rf "$WORK"

echo "=== Imports: the checked text may be in an import cycle before its file exists ==="
WORK="$(mktemp -d)"
mkdir -p "$WORK/src/lib"
printf 'import "new.oc";\nfn b() -> i32 { return a(); }\n' > "$WORK/src/b.oc"
printf 'import "./new.oc";\nfn b() -> i32 { return a(); }\n' > "$WORK/src/dot.oc"
printf 'import "../new.oc";\nfn b() -> i32 { return a(); }\n' > "$WORK/src/lib/up.oc"
for file in new.oc b.oc dot.oc lib/up.oc; do
  for path in src/new.oc "$WORK/src/new.oc"; do
    TOTAL=$((TOTAL + 1))
    got="$(cd "$WORK" && printf 'import "%s";\npub fn a() -> i32 { return 1; }\nfn main() { print(a()); }\n' "$file" | "$OCC" check - --assume-path "$path" 2>&1 || true)"
    if [ -z "$got" ]; then
      echo "  [PASS] unsaved new.oc imports $file ($([ "$path" = src/new.oc ] && echo relative || echo absolute) path)"
      PASS=$((PASS + 1))
    else
      echo "  [FAIL] unsaved $path imports $file, printed: $got"
      exit 1
    fi
  done
done
rm -rf "$WORK"

echo "=== A program in a directory named std is not the standard library ==="
WORK="$(mktemp -d)"
mkdir -p "$WORK/std/app"
cp tests/probes/probe_own_sys_close.oc "$WORK/std/app/close.oc"
# the C backend renames a program's kill, but not one of std
printf 'fn kill(x: i32) -> i32 { return x + 1; }\nfn main() { print(kill(1)); }\n' > "$WORK/std/app/kill.oc"
for case in "close:error: file descriptor 'fd' leaked at end of scope without sys_close (CWE-775)" "kill:2"; do
  for backend in c native; do
    TOTAL=$((TOTAL + 1))
    got="$({ "$OCC" run "$WORK/std/app/${case%%:*}.oc" --backend "$backend" 2>&1 || true; } | sed 's/.*security error/error/')"
    if [ "$got" = "${case#*:}" ]; then
      echo "  [PASS] std/app/${case%%:*}.oc ($backend): $got"
      PASS=$((PASS + 1))
    else
      echo "  [FAIL] std/app/${case%%:*}.oc ($backend) printed: $got"
      exit 1
    fi
  done
done
# ... nor is one next to a sys/linux.oc of its own, named without its directory as editors do.
# linked/lib is next to a std and has a link to its sys/linux.oc (where links work).
mkdir -p "$WORK/lib/sys" "$WORK/linked/lib/sys" "$WORK/linked/std/sys"
touch "$WORK/lib/sys/linux.oc" "$WORK/linked/std/sys/linux.oc"
ln -s ../../std/sys/linux.oc "$WORK/linked/lib/sys/linux.oc" 2>/dev/null || touch "$WORK/linked/lib/sys/linux.oc"
for dir in std/app lib lib/sys linked/lib linked/lib/sys; do
  TOTAL=$((TOTAL + 1))
  printf 'fn __own() { }\nfn main() { __own(); }\n' > "$WORK/$dir/own.oc"
  got="$(cd "$WORK/$dir" && "$OCC" check - --assume-path own.oc < own.oc 2>&1 || true)"
  if grep -q "^own.oc:1:4: error: names starting with __ are reserved for the compiler: '__own'" <<<"$got"; then
    echo "  [PASS] $dir/own.oc cannot use a reserved name"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $dir/own.oc printed: $got"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== The files of the standard library have no errors, also when named without their directory ==="
TOTAL=$((TOTAL + 1))
n=0
for file in std/*.oc std/sys/*.oc; do
  got="$(cd "$(dirname "$file")" && "$OCC" check - --assume-path "$(basename "$file")" < "$(basename "$file")" 2>&1 || true)"
  if [ -n "$got" ]; then
    echo "  [FAIL] $file printed: $got"
    exit 1
  fi
  n=$((n + 1))
done
echo "  [PASS] $n files"
PASS=$((PASS + 1))

echo "=== Enums, generics and variables: no entry of a full table is dropped silently ==="
WORK="$(mktemp -d)"
# the 65th enum was an "unknown type", the 257th generic "not generic", and after 512 variables in
# one function, in scope together or not, T could not be inferred
python3 -c '
import sys
d = sys.argv[1]
def w(name, text): open(d + "/" + name + ".oc", "w").write(text)
E = "enum E { A, B }\nfn id<T>(x: T) -> T { return x; }\n"
n = 300
w("enums", "".join("enum E%d { A%d, B%d }\n" % (i, i, i) for i in range(n)) + "fn main() { let e: E299 = E299.B299; match e { E299.A299 => { print(1); } E299.B299 => { print(2); } } }\n")
w("generics", "".join("fn g%d<T>(x: T) -> T { return x; }\nstruct S%d<T> { v: T }\n" % (i, i) for i in range(n)) + "fn main() { let s: S299<i32> = S299<i32> { v: 5 }; print(g0(g299(s.v))); }\n")
w("blocks", E + "fn main() {\n" + "".join("    { let v%d: i32 = %d; }\n" % (i, i) for i in range(700)) + "    let z: i64 = 9;\n    print(id(z));\n}\n")
many = "".join("    let v%d: i32 = %d;\n" % (i, i) for i in range(600))
w("match", E + "fn main() {\n" + many + "    let e: E = E.B;\n    match e { E.A => { } E.B => { } }\n}\n")
w("infer", E + "fn main() {\n" + many + "    print(id(v599));\n}\n")
# pointers in one function: 150 structs linked to a chain by a callee, and 60 pointers that may each
# point to any of 60 structs, more than the alias table holds: a store through one reaches the last
T = "struct T { s: string, n: *mut T }\nfn link(a: *mut T, b: *mut T) { a.n = b; }\nfn set(t: *mut T, v: string) { t.s = v; }\n"
def structs(n): return "".join("    let mut t%d: T = T { s: \"a\", n: (0).as(*mut T) };\n    let mut q%d: *mut T = &mut t%d;\n" % (i, i, i) for i in range(n))
w("linked", T + "fn main() {\n" + structs(150) + "".join("    link(q%d, q%d);\n" % (i, i + 1) for i in range(149)) + "    t0.n.n.s = \"third\";\n    print(t2.s);\n}\n")
w("dense", T + "fn f(v: string) -> string {\n" + structs(60) + "    for i in 0..3 {\n" + "".join("        q%d = q%d;\n" % (i, (i + 1) % 60) for i in range(60)) + "    }\n    set(q0, v);\n    return t59.s;\n}\nfn g() -> string {\n    let b: [2]u8 = [65, 66];\n    return f(b[0..2]);\n}\nfn main() { print(g()); }\n")
' "$WORK"
limit="error: compiler limit: more than 512 parameters and variables in one function"
for case in "enums:2" "generics:5" "blocks:9" "match:$limit" "infer:$limit" \
  "linked:third" "dense:error: borrowed argument 'b' does not live long enough ('f' may store it through a pointer that outlives it)"; do
  for backend in c native; do
    TOTAL=$((TOTAL + 1))
    got="$({ "$OCC" run "$WORK/${case%%:*}.oc" --backend "$backend" 2>&1 || true; } | sed -n '1{s/^.*\.oc:[0-9]*:[0-9]*: //;p;}')"
    if [ "$got" = "${case#*:}" ]; then
      echo "  [PASS] ${case%%:*} ($backend): $got"
      PASS=$((PASS + 1))
    else
      echo "  [FAIL] ${case%%:*} ($backend) printed: $(echo "$got" | head -3)"
      exit 1
    fi
  done
done
rm -rf "$WORK"

echo "=== Many functions: compile time grows linearly with them (#160) ==="
TOTAL=$((TOTAL + 1))
WORK="$(mktemp -d)"
# 20,000 functions, each calling the one before: about 2 s to check, build and run here; every
# lookup by name walked all of them before, which took minutes.
want="$(python3 -c '
import sys
n = 20000
with open(sys.argv[1], "w") as f:
    f.write("fn f0(a: i64) -> i64 { return a; }\n")
    f.write("".join("fn f%d(a: i64) -> i64 { return f%d(a) + %d; }\n" % (i, i - 1, i % 97) for i in range(1, n)))
    f.write("fn main() { print(f%d(2)); }\n" % (n - 1))
print(2 + sum(i % 97 for i in range(1, n)))
' "$WORK/chain.oc")"
start=$(date +%s)
got="$({ "$OCC" check "$WORK/chain.oc" && "$OCC" run "$WORK/chain.oc" --backend native; } 2>&1 || true)"
took=$(( $(date +%s) - start ))
if [ "$got" = "$want" ] && [ "$took" -le 30 ]; then
  echo "  [PASS] 20,000 functions checked, built and run in ${took}s"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] 20,000 functions took ${took}s (limit 30s) and printed: $got"
  exit 1
fi
rm -rf "$WORK"

echo "=== A function with 30,000 ifs: checking it takes linear time (#284) ==="
TOTAL=$((TOTAL + 1))
WORK="$(mktemp -d)"
# Under a second here. The blocks where branches meet had lower numbers than the branches, so each if
# cost the checkers another round over all of them: minutes for the descriptor.
python3 -c '
print("import \"std/mem.oc\";\nextern fn sys_open(path: *u8, flags: i32, mode: u32) -> i32;\nextern fn sys_close(fd: i32) -> i32;")
print("fn main() {\n    let mut a: Arena = arena_init(4096);\n    let s: []i64 = arena_slice<i64>(&mut a, 1);\n    let mut fd: i32 = -1;")
print("    unsafe { fd = sys_open(\"x\".ptr, 0, 0); }\n    let mut x: i64 = 1;")
print("    if x > 9 { x = s[0]; }\n" * 30000 + "    print(x);\n    if fd >= 0 { unsafe { sys_close(fd); } }\n    arena_deinit(&mut a);\n}")
' > "$WORK/ifs.oc"
start=$(date +%s)
got="$("$OCC" check "$WORK/ifs.oc" 2>&1 || true)"
took=$(( $(date +%s) - start ))
if [ -z "$got" ] && [ "$took" -le 15 ]; then
  echo "  [PASS] checked in ${took}s"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] took ${took}s (limit 15s) and printed: $got"
  exit 1
fi
rm -rf "$WORK"

echo "=== A large program: compile time grows linearly with every kind of declaration ==="
TOTAL=$((TOTAL + 1))
WORK="$(mktemp -d)"
# 150,000 lines: 5,000 times a constant, structs, an enum, an error type and generics, with the
# same names in all five files (only the constants differ: a wrong one changes the sum). A second
# or two to check, build and run here; when each lookup of a struct, enum, constant or generic
# walked all of them it took minutes, and the tables held 512 structs, 2,048 constants, 1,024
# instantiations and 262,144 relocations (--panic-loc adds two for each statement).
want="$(python3 -c '
import sys
unit = """
let LIMIT@: i32 = #;
enum Kind@ { Low, High }
enum Fault@ { Empty }
struct Item@ { id: i32, name: string }
struct Pair@<A, B> { first: A, second: B }

fn swap@<A, B>(p: Pair@<A, B>) -> Pair@<B, A> {
    return Pair@<B, A> { first: p.second, second: p.first };
}
fn kind@(n: i32) -> Kind@ {
    if n < LIMIT@ { return Kind@.Low; }
    return Kind@.High;
}
fn last@(items: []Item@) -> i32!Fault@ {
    if items.len == 0 { return Err(Fault@.Empty); }
    return Ok(items[items.len - 1].id);
}
pub fn run@(n: i32) -> i32 {
    let items: [2]Item@ = [Item@ { id: n, name: "a" }, Item@ { id: n + 1, name: "bc" }];
    let p: Pair@<i32, string> = Pair@<i32, string> { first: n, second: items[1].name };
    let q: Pair@<string, i32> = swap@<i32, string>(p);
    let id: i32 = last@(items[0..2]) catch 0;
    match kind@(n) {
        Low => { return q.second + id; }
        High => { return q.first.len.as(i32); }
    }
    return 0;
}
"""
n = 5000
for k in range(5):
    with open(sys.argv[1] + "/part%d.oc" % k, "w") as f:
        for i in range(n // 5): f.write(unit.replace("@", str(i)).replace("#", str(5 * i + k)))
with open(sys.argv[1] + "/large.oc", "w") as f:
    f.write("".join("import \"part%d.oc\" as part%d;\n" % (k, k) for k in range(5)))
    f.write("fn main() {\n    let mut t: i32 = 0;\n" + "".join("    t = (t + part%d.run%d(2500)) %% 9973;\n" % (i % 5, i // 5) for i in range(n)) + "    print(t);\n}\n")
print(sum(5001 if 2500 < i else 2 for i in range(n)) % 9973)
' "$WORK")"
start=$(date +%s)
got="$({ "$OCC" check "$WORK/large.oc" && "$OCC" run "$WORK/large.oc" --backend native --panic-loc; } 2>&1 || true)"
if [ "$(uname -s | cut -c1-5)" != "MINGW" ] && [ "$(uname -s | cut -c1-4)" != "MSYS" ]; then
  # The C text alone, with a C compiler that does nothing: a real one takes 15 s and more.
  mkdir "$WORK/stub"
  printf '#!/bin/sh\nexit 1\n' > "$WORK/stub/cc"
  chmod +x "$WORK/stub/cc"
  PATH="$WORK/stub:$PATH" "$OCC" build "$WORK/large.oc" -o "$WORK/x" --backend c --emit-c "$WORK/large.c" > /dev/null 2>&1 || true
  grep -q '^int32_t run999\$m5' "$WORK/large.c" || got="no C text"
fi
took=$(( $(date +%s) - start ))
if [ "$got" = "$want" ] && [ "$took" -le 30 ]; then
  echo "  [PASS] 150,000 lines checked, built and run, and written as C, in ${took}s"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] 150,000 lines took ${took}s (limit 30s) and printed: ${got:0:500} (want $want)"
  exit 1
fi
rm -rf "$WORK"

if [ "$(uname -s | cut -c1-5)" != "MINGW" ] && [ "$(uname -s | cut -c1-4)" != "MSYS" ]; then
echo "=== C backend: a large program is compiled in four parts at once, an optimized one in one ==="
WORK="$(mktemp -d)"
# The parts share the arguments of main and the location that --panic-loc reports. The cc in
# front of the real one notes what it is asked for, and fails for part 2 when told to.
python3 -c '
import sys
with open(sys.argv[1], "w") as f:
    f.write("fn f0(a: i32) -> i32 { return a; }\n")
    f.write("".join("fn f%d(a: i32) -> i32 { return f%d(a) + %d; }\n" % (i, i - 1, i % 7) for i in range(1, 3000)))
    f.write("fn third(a: []i32, i: usize) -> i32 {\n    return a[i];\n}\n")
    f.write("fn main(argc: i32, argv: **u8) {\n    let a: [3]i32 = [1, 2, 3];\n    print(f2999(argc));\n    print(third(a[0..3], argc.as(usize)));\n}\n")
' "$WORK/large.oc"
mkdir "$WORK/bin"
printf '#!/bin/sh\necho "$*" | grep -o "__OC_PART=." >> "%s/log"\ncase "$BREAK_PART,$*" in 2,*__OC_PART=2*) exit 1;; esac\nPATH="${PATH#*:}" exec cc "$@"\n' "$WORK" > "$WORK/bin/cc"
chmod +x "$WORK/bin/cc"
in_parts() { : > "$WORK/log"; PATH="$WORK/bin:$PATH" "$OCC" "$@" 2>&1 || true; }
sum="$(python3 -c 'print(1 + sum(i % 7 for i in range(1, 3000)))')"
loc="$WORK/large.oc:3002:5"
for case in "four parts|-|$sum 2 |4" "one file with -O1|-O1|$sum 2 |0"; do
  IFS='|' read -r name opt want parts <<<"$case"
  TOTAL=$((TOTAL + 1))
  [ "$opt" = "-" ] && opt=""
  got="$(in_parts run "$WORK/large.oc" $opt | tr '\n' ' ')"
  used="$(sort -u "$WORK/log" | wc -l | tr -d ' ')"
  if [ "$got" = "$want" ] && [ "$used" = "$parts" ]; then
    echo "  [PASS] $name: $got"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $name: $used parts (want $parts), printed: ${got:0:500} (want $want)"
    exit 1
  fi
done
TOTAL=$((TOTAL + 2))
got="$(in_parts run "$WORK/large.oc" --panic-loc -- x y | tr '\n' ' ')"
if [ "$got" = "$((sum + 2)) panic: slice index out of bounds at $loc " ]; then
  echo "  [PASS] arguments and panic locations across parts: $got"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] arguments and panic locations across parts printed: ${got:0:500}"
  exit 1
fi
got="$(BREAK_PART=2 in_parts build "$WORK/large.oc" -o "$WORK/out" | tr '\n' ' ')"
if [ "$got" = "error: C compiler failed: cc " ] && [ ! -e "$WORK/out" ]; then
  echo "  [PASS] a part that does not compile is an error"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] a part that does not compile printed: ${got:0:500}"
  exit 1
fi
TOTAL=$((TOTAL + 1))
# A cc that takes 30 seconds, and Ctrl-C (SIGINT to the process group) after one.
mkdir "$WORK/slow" "$WORK/tmp"
printf '#!/bin/sh\nexec sleep 30\n' > "$WORK/slow/cc"
chmod +x "$WORK/slow/cc"
got="$(PATH="$WORK/slow:$PATH" TMPDIR="$WORK/tmp" python3 -c '
import os, signal, subprocess, sys, time
# not inherited: a suite that was started with & ignores SIGINT
normal = lambda: signal.signal(signal.SIGINT, signal.SIG_DFL)
p = subprocess.Popen([sys.argv[1], "build", sys.argv[2], "-o", sys.argv[3]], start_new_session=True, preexec_fn=normal, stdout=subprocess.DEVNULL)
time.sleep(1)
os.killpg(p.pid, signal.SIGINT)
status = p.wait(timeout=10)
time.sleep(0.2)
try:
    os.killpg(p.pid, signal.SIGKILL)
    print("status", status, "with compilers still running")
except ProcessLookupError:
    print("status", status)
' "$OCC" "$WORK/large.oc" "$WORK/out" 2>&1 || true)"
if [ "$got" = "status 1" ] && [ -z "$(ls "$WORK/tmp")" ]; then
  echo "  [PASS] Ctrl-C stops the compilers of all parts"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] Ctrl-C while the parts compile: ${got:0:500}; left behind: $(ls "$WORK/tmp")"
  exit 1
fi
rm -rf "$WORK"
fi

echo "=== Native: more than 65,536 calls and overflow checks in a program ==="
TOTAL=$((TOTAL + 1))
WORK="$(mktemp -d)"
# 35,000 calls and as many overflow checks: each needs a fixup, and the table held 65,536.
python3 -c '
import sys
with open(sys.argv[1], "w") as f:
    f.write("fn g(a: i64) -> i64 { let mut s: i64 = a; while s > 100 { s = s - 1; } return s; }\n")
    for k in range(350):
        f.write("fn h%d(a: i64) -> i64 {\n    let mut x: i64 = a;\n" % k + "    x = g(x) + 1;\n" * 100 + "    return x;\n}\n")
    f.write("fn main() {\n    let mut x: i64 = 0;\n" + "".join("    x = h%d(x);\n" % k for k in range(350)) + "    print(x);\n}\n")
' "$WORK/fix.oc"
got="$("$OCC" run "$WORK/fix.oc" --backend native 2>&1 || true)"
if [ "$got" = "101" ]; then
  echo "  [PASS] 70,000 call and check fixups build and run"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] 70,000 call and check fixups printed: $got"
  exit 1
fi
rm -rf "$WORK"

echo "=== A long function: compile time grows linearly with its statements (#159) ==="
TOTAL=$((TOTAL + 1))
WORK="$(mktemp -d)"
# 60,000 statements in main: about 1 s to check here; lowering rebuilt the statement list once
# per statement before, which took over a minute.
python3 -c '
import sys
with open(sys.argv[1], "w") as f:
    f.write("fn id(a: i64) -> i64 { return a; }\nfn main() {\n    let mut t: i64 = 0;\n")
    f.write("    t = t + id(1);\n" * 60000)
    f.write("    print(t);\n}\n")
' "$WORK/long.oc"
start=$(date +%s)
got="$({ "$OCC" check "$WORK/long.oc" && echo ok; } 2>&1 || true)"
took=$(( $(date +%s) - start ))
if [ "$got" = "ok" ] && [ "$took" -le 30 ]; then
  echo "  [PASS] 60,000 statements in one function checked in ${took}s"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] 60,000 statements took ${took}s (limit 30s) and printed: $got"
  exit 1
fi
rm -rf "$WORK"

echo "=== A long match: 1000 and 2000 arms build and run cleanly (CFG dataflow removes the 1024-branch limit) ==="
WORK="$(mktemp -d)"
python3 -c '
import sys
for arms, name, nvar, last in ((1000, "m1000.oc", 1500, 999), (2000, "m2000.oc", 2100, 1999)):
    s = "enum Op { " + ", ".join("V%d" % i for i in range(nvar)) + " }\nfn f(e: Op) -> i32 {\n    match e {\n"
    s += "".join("        Op.V%d => { return %d; }\n" % (i, i) for i in range(arms))
    s += "        _ => { return -1; }\n    }\n}\nfn main() {\n    print(f(Op.V5));\n    print(f(Op.V%d));\n    print(f(Op.V%d));\n}\n" % (last, nvar - 1)
    open(sys.argv[1] + "/" + name, "w").write(s)
' "$WORK"
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  got="$({ "$OCC" run "$WORK/m1000.oc" --backend "$backend" 2>&1 || true; } | tr '\n' ' ')"
  if [ "$got" = "5 999 -1 " ]; then
    echo "  [PASS] a match of 1000 arms builds and runs ($backend)"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] a match of 1000 arms ($backend) printed: $got"
    exit 1
  fi
  TOTAL=$((TOTAL + 1))
  got2="$({ "$OCC" run "$WORK/m2000.oc" --backend "$backend" 2>&1 || true; } | tr '\n' ' ')"
  if [ "$got2" = "5 1999 -1 " ]; then
    echo "  [PASS] a match of 2000 arms builds and runs ($backend)"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] a match of 2000 arms ($backend) printed: $got2"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== Dense CFG state: 400 locals + 100 if blocks (scalar fast-path and spill arena) ==="
WORK="$(mktemp -d)"
python3 -c '
import sys
# 1. 400 scalar locals + 100 empty if blocks
s1 = "fn main() {\n" + "".join("    let x%d: i64 = %d;\n" % (i, i) for i in range(400))
s1 += "".join("    if x%d == 0 {}\n" % (i % 400) for i in range(100))
s1 += "    print(x399);\n}\n"
open(sys.argv[1] + "/dense_scalar.oc", "w").write(s1)
# 2. 400 pointer/arena locals + 100 if blocks (>16 MiB CFG state -> exercises spill workspace)
s2 = "import \"std/mem.oc\";\nfn main() {\n    let mut a: Arena = arena_init(65536);\n"
s2 += "".join("    let p%d: *mut i64 = arena_new<i64>(&mut a);\n" % i for i in range(400))
s2 += "".join("    if p%d.as(usize) == 0 {}\n" % (i % 400) for i in range(100))
s2 += "    *p399 = 42;\n    print(*p399);\n    arena_deinit(&mut a);\n}\n"
open(sys.argv[1] + "/dense_ptr.oc", "w").write(s2)
# 3. Same 400 pointer locals + 100 if blocks, with a UAF after arena_reset (must still reject!)
s3 = s2.replace("*p399 = 42;", "arena_reset(&mut a);\n    *p399 = 42;")
open(sys.argv[1] + "/dense_ptr_uaf.oc", "w").write(s3)
' "$WORK"
for name_want in "dense_scalar.oc|399 " "dense_ptr.oc|42 "; do
  fname="${name_want%%|*}"
  want="${name_want#*|}"
  for backend in c native; do
    TOTAL=$((TOTAL + 1))
    got="$({ "$OCC" run "$WORK/$fname" --backend "$backend" 2>&1 || true; } | tr '\n' ' ')"
    if [ "$got" = "$want" ]; then
      echo "  [PASS] $fname builds and runs ($backend)"
      PASS=$((PASS + 1))
    else
      echo "  [FAIL] $fname ($backend) printed: $got"
      exit 1
    fi
  done
done
TOTAL=$((TOTAL + 1))
got_uaf="$({ "$OCC" check "$WORK/dense_ptr_uaf.oc" 2>&1 || true; } | head -n 1)"
if grep -q "use-after-free: variable 'p399' used after arena 'a' was reset" <<<"$got_uaf"; then
  echo "  [PASS] dense_ptr_uaf.oc still rejects UAF in spill workspace"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] dense_ptr_uaf.oc printed: $got_uaf"
  exit 1
fi
rm -rf "$WORK"

echo "=== Dataflow: copy chains across a loop back edge (no fail-open iteration cap) ==="
# Each round of a checker's fixed-point iteration carries a fact across one back edge, so k
# copies shifted in a loop need k rounds. Past a too-low cap the checkers used to stop early
# and accept the program; they must converge or fail closed.
WORK="$(mktemp -d)"
python3 -c '
import sys
d, k = sys.argv[1], int(sys.argv[2])
def chain(decl0, decl_i, shift, tail, k):
    L = [decl0] + [decl_i % i for i in range(1, k + 1)]
    L += ["        let mut i: usize = 0;", "        while i < %d {" % (k + 2)]
    L += ["            " + shift % (j, j - 1) for j in range(k, 0, -1)]
    L += ["            i = i + 1;", "        }"] + tail
    return L
m = ["import \"std/mem.oc\";", "fn main() {", "    let mut a: Arena = arena_init(4096);", "    let mut b: Arena = arena_init(4096);"]
m += chain("        let p0: MutBytes = arena_bytes(&mut b, 8);", "        let mut p%d: MutBytes = arena_bytes(&mut a, 8);", "p%d = p%d;",
           ["        arena_deinit(&mut b);", "        print(bytes_get(p%d, 0));" % k], k)
m += ["    arena_deinit(&mut a);", "}"]
open(d + "/chain_mem.oc", "w").write("\n".join(m) + "\n")
t = ["import \"std/mem.oc\";", "import \"std/os.oc\";", "extern fn system(cmd: *u8) -> i32;", "fn main() {", "    let mut a: Arena = arena_init(4096);"]
t += chain("        let s0: string = env_get(&mut a, \"CMD\");", "        let mut s%d: string = \"true\";", "s%d = s%d;",
           ["        unsafe { let _ = system(s%d.ptr); }" % k], k)
t += ["    arena_deinit(&mut a);", "}"]
open(d + "/chain_taint.oc", "w").write("\n".join(t) + "\n")
kf = 60
f = ["extern fn sys_open(path: *u8, flags: i32, mode: u32) -> i32;", "extern fn sys_close(fd: i32) -> i32;", "fn main() {", "    unsafe {"]
f += chain("        let g0: i32 = sys_open(\"/dev/null\".ptr, 0, 0);\n        if g0 < 0 { return; }", "        let mut g%d: i32 = 0;", "g%d = g%d;",
           ["        let _ = sys_close(g0);", "        print(sys_close(g%d));" % kf], kf)
f += ["    }", "}"]
open(d + "/chain_fd.oc", "w").write("\n".join(f) + "\n")
' "$WORK" 200
for case in "chain_mem.oc|use-after-free: variable 'p200' used after arena 'b' was deinitialized" \
            "chain_taint.oc|tainted external input passed to command sink 'system'" \
            "chain_fd.oc|double close of file descriptor 'g60'"; do
  fname="${case%%|*}"
  want="${case#*|}"
  TOTAL=$((TOTAL + 1))
  got="$({ "$OCC" check "$WORK/$fname" 2>&1 || true; } | head -n 1)"
  if grep -qF "$want" <<<"$got"; then
    echo "  [PASS] $fname rejected after the chain converges"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $fname printed: $got"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== Read-only slices: loops in loops that all pass slices on ==="
# Each loop is followed until it brings nothing new, in every round of the one around it, so two more
# levels took four times as long: there is a limit.
TOTAL=$((TOTAL + 1))
WORK="$(mktemp -d)"
python3 - "$WORK" <<'PY'
import sys
L = ["fn main() {", "let e: [2]i64 = [1, 2]; let mut m: [2]i64 = [1, 2]; let mut s: []i64 = m[..];"]
for k in range(10):
    L.append("for i%d in 0..2 { let mut s%d: []i64 = m[..]; let mut t%d: []i64 = m[..]; let mut u%d: []i64 = m[..];" % (k, k, k, k))
    L.append("for j%d in 0..2 { u%d = t%d; t%d = s%d; s%d = e[..];" % (k, k, k, k, k, k))
open(sys.argv[1] + "/loops.oc", "w").write("\n".join(L + ["} }"] * 10 + ["s[0] = 1;", "}"]) + "\n")
open(sys.argv[1] + "/pointer.oc", "w").write("\n".join(["fn at(s: []i64) -> *mut i64 { return &mut s[0]; }"] + L + ["} }"] * 10 + ["*at(s) = 1;", "}"]) + "\n")
PY
for f in loops pointer; do # writing through a slice, and through a pointer from a function
  if out="$("$OCC" check "$WORK/$f.oc" 2>&1)" || ! grep -q "error: compiler limit: this function has too many slices, or loops in loops" <<<"$out"; then
    echo "  [FAIL] $f.oc: expected the compiler limit, got: $out"
    exit 1
  fi
done
echo "  [PASS] 20 loops in one another are refused quickly"
PASS=$((PASS + 1))
rm -rf "$WORK"

echo "=== File descriptors: more live copies than the alias table holds ==="
# The checker tracks up to 64 copies of descriptors at once. A copy past that used to be dropped,
# hiding a double close (from 17 copies on); now the function is rejected as a compiler limit.
WORK="$(mktemp -d)"
python3 -c '
import sys
for n in (64, 65):
    L = ["extern fn sys_open(path: *u8, flags: i32, mode: u32) -> i32;", "extern fn sys_close(fd: i32) -> i32;", "fn main() {", "    unsafe {",
         "        let fd: i32 = sys_open(\"/dev/null\".ptr, 0, 0);", "        if fd < 0 { return; }"]
    L += ["        let g%d: i32 = fd;" % i for i in range(1, n + 1)]
    L += ["        let _ = sys_close(fd);", "        print(sys_close(g%d));" % n, "    }", "}"]
    open(sys.argv[1] + "/fd_copies_%d.oc" % n, "w").write("\n".join(L) + "\n")
' "$WORK"
for case in "fd_copies_64.oc|double close of file descriptor 'g64'" \
            "fd_copies_65.oc|compiler limit: more than 64 copies of file descriptors"; do
  fname="${case%%|*}"
  want="${case#*|}"
  TOTAL=$((TOTAL + 1))
  got="$({ "$OCC" check "$WORK/$fname" 2>&1 || true; } | head -n 1)"
  if grep -qF "$want" <<<"$got"; then
    echo "  [PASS] $fname rejected: $want"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $fname printed: $got"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== CFG: break and continue in loops nested more than 64 deep ==="
# The CFG builder keeps 64 enclosing loops. Deeper, break used to jump to an outer loop's exit, so
# a use after reset reached only through that break was accepted; now the function is rejected.
WORK="$(mktemp -d)"
python3 -c '
import sys
for d in (64, 65):
    L = ["import \"std/mem.oc\";", "fn main() {", "    let mut a: Arena = arena_init(4096);",
         "    let mut p: MutBytes = arena_bytes(&mut a, 8);", "    bytes_set(p, 0, 5);"]
    ind = "    "
    for k in range(1, d + 1):
        L += [ind + "let mut i%d: usize = 0;" % k, ind + "while i%d < 1 {" % k]
        ind += "    "
        L.append(ind + "i%d = i%d + 1;" % (k, k))
        if k == d - 1:
            L.append(ind + "p = arena_bytes(&mut a, 8);")
    L += [ind + "arena_reset(&mut a);", ind + "if i%d == 1 { break; }" % d, ind + "p = arena_bytes(&mut a, 8);"]
    for k in range(d, 0, -1):
        ind = ind[:-4]
        L.append(ind + "}")
        if k == d:
            L.append(ind + "print(bytes_get(p, 0));")
    L += ["    arena_deinit(&mut a);", "}"]
    open(sys.argv[1] + "/nest_%d.oc" % d, "w").write("\n".join(L) + "\n")
' "$WORK"
for case in "nest_64.oc|use-after-free: variable 'p' used after arena 'a' was reset" \
            "nest_65.oc|compiler limit: loops nested more than 64 deep"; do
  fname="${case%%|*}"
  want="${case#*|}"
  TOTAL=$((TOTAL + 1))
  got="$({ "$OCC" check "$WORK/$fname" 2>&1 || true; } | head -n 1)"
  if grep -qF "$want" <<<"$got"; then
    echo "  [PASS] $fname rejected: $want"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $fname printed: $got"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== Top-level constants: integer-to-pointer casts need unsafe ==="
# A constant cannot be inside `unsafe`, so only the literal null `(0).as(*T)` may be a pointer
# constant. `(4096).as(*mut u8)` used to be accepted at the top level (and C and native disagreed
# on its value), while the same cast in a function needs `unsafe`.
WORK="$(mktemp -d)"
printf 'let G: *mut u8 = (4096).as(*mut u8);\nfn main() { print(*G); }\n' > "$WORK/const_ptr.oc"
printf 'let G: *u8 = ((4096).as(usize)).as(*u8);\nfn main() { print(*G); }\n' > "$WORK/const_ptr_nested.oc"
printf 'let G: &u8 = (4096).as(&u8);\nfn main() { print(*G); }\n' > "$WORK/const_ref.oc"
printf 'let H: *u64 = (0).as(*u64);\nfn main() { print(H.as(usize)); }\n' > "$WORK/const_null.oc"
for fname in const_ptr.oc const_ptr_nested.oc const_ref.oc; do
  TOTAL=$((TOTAL + 1))
  got="$({ "$OCC" check "$WORK/$fname" 2>&1 || true; } | head -n 1)"
  if grep -qF "casting an integer to a pointer requires an \`unsafe\` block" <<<"$got"; then
    echo "  [PASS] $fname rejected"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $fname printed: $got"
    exit 1
  fi
done
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  got="$({ "$OCC" run "$WORK/const_null.oc" --backend "$backend" 2>&1 || true; } | tr '\n' ' ')"
  if [ "$got" = "0 " ]; then
    echo "  [PASS] const_null.oc: a null pointer constant is allowed ($backend)"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] const_null.oc ($backend) printed: $got"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== Defer: a name shadowed after more than 256 declarations (#188) ==="
# A defer body is copied to every exit, so a later let that shadows a name it uses is an error.
# The check used to stop after 256 names, and the defer then silently used the new variable.
WORK="$(mktemp -d)"
python3 -c '
import sys
L = ["fn main() {", "    let x: i32 = 1;", "    if x == 1 {", "        defer { print(x); }"]
L += ["        let v%d: i32 = %d;" % (i, i) for i in range(300)]
L += ["        let x: i32 = 2;", "        print(0);", "    }", "}"]
open(sys.argv[1] + "/defer_shadow_300.oc", "w").write("\n".join(L) + "\n")
' "$WORK"
TOTAL=$((TOTAL + 1))
got="$({ "$OCC" check "$WORK/defer_shadow_300.oc" 2>&1 || true; } | head -n 1)"
if grep -qF "'x' shadows a name used by a pending defer" <<<"$got"; then
  echo "  [PASS] defer_shadow_300.oc rejected"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] defer_shadow_300.oc printed: $got"
  exit 1
fi
rm -rf "$WORK"

echo "=== Defer: break in a loop nested more than 32 deep (#189) ==="
# break runs only the defers of its own loop. The defer expansion kept 32 loops, so a break in
# a 33rd ran the enclosing loop's defer too; it now keeps 64, the CFG builder's limit.
WORK="$(mktemp -d)"
python3 -c '
import sys
d = 33
L = ["fn main() {"]
ind = "    "
for k in range(1, d + 1):
    L += [ind + "let mut i%d: i32 = 0;" % k, ind + "while i%d < 1 {" % k]
    ind += "    "
    L.append(ind + "i%d = i%d + 1;" % (k, k))
    if k == d - 1:
        L.append(ind + "defer { print(100); }")
L.append(ind + "if i%d == 1 { break; }" % d)
for k in range(d, 0, -1):
    ind = ind[:-4]
    L.append(ind + "}")
L.append("}")
open(sys.argv[1] + "/defer_break_33.oc", "w").write("\n".join(L) + "\n")
' "$WORK"
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  got="$({ "$OCC" run "$WORK/defer_break_33.oc" --backend "$backend" 2>&1 || true; } | tr '\n' ' ')"
  if [ "$got" = "100 " ]; then
    echo "  [PASS] defer_break_33.oc runs the defer once ($backend)"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] defer_break_33.oc ($backend) printed: $got"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== C backend: program names that C headers also declare (#190) ==="
# Every function, struct and constant the program defines gets its own name in the generated C,
# so names the included headers declare (kill, stat, index, ...) cannot clash with them.
WORK="$(mktemp -d)"
cat > "$WORK/c_names.oc" <<'OC'
let index: i32 = 5;
let kill: i32 = 6;
struct stat { a: i32 }
struct sigaction { b: i32 }
fn signal(x: i32) -> i32 { return x + 1; }
fn wait(x: i32) -> i32 { return x * 2; }
fn select(x: i32) -> i32 { return x - 1; }
fn exit(code: i32) -> i32 { return code + 100; }
fn read(n: i32) -> i32 { return n + 1000; }
fn uses_shadows(index: i32) -> i32 { let kill: i32 = 1; return index + kill; }
fn main() {
    let s: stat = stat { a: 3 };
    let g: sigaction = sigaction { b: 4 };
    let p: *stat = &s;
    print(index + kill);
    print(s.a + g.b + p.a);
    print(signal(1) + wait(2) + select(3));
    print(exit(1));
    print(read(2));
    print(uses_shadows(10));
    let stat: i32 = 9;
    print(stat);
}
OC
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  got="$({ "$OCC" run "$WORK/c_names.oc" --backend "$backend" 2>&1 || true; } | tr '\n' ' ')"
  if [ "$got" = "11 10 8 101 1002 11 9 " ]; then
    echo "  [PASS] c_names.oc ($backend)"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] c_names.oc ($backend) printed: $got"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== Fixed arrays of 2^31 elements or more: bounds and null checks (#191) ==="
# cmp's 32-bit immediate is sign-extended, so native compared an index against a length of
# 2^31..2^32-1 as about 2^64 and read past the array; from 2^32 on the compiler itself panicked
# ("invalid unsigned cast") instead of compiling. A null pointer must report the null dereference.
WORK="$(mktemp -d)"
for n in 3000000000 8589934592; do
  cat > "$WORK/big_$n.oc" <<OC
fn main() {
    let mut arr: [16]u8 = [0];
    arr[0] = 104; arr[1] = 105; arr[2] = 33;
    let mut q: *[$n]u8 = (0).as(*[$n]u8);
    unsafe { q = (&arr).as(*[$n]u8); }
    print(q[1]);
    print(*q);
    let i: usize = $n;
    print(q[i]);
}
OC
  printf 'fn main() {\n    let q: *mut [%s]u8 = (0).as(*mut [%s]u8);\n    q[5] = 7;\n}\n' "$n" "$n" > "$WORK/null_$n.oc"
  for backend in c native; do
    TOTAL=$((TOTAL + 1))
    got="$({ "$OCC" run "$WORK/big_$n.oc" --backend "$backend" 2>&1 || true; } | tr '\n' ' ')"
    if [ "$got" = "105 hi! panic: slice index out of bounds " ]; then
      echo "  [PASS] big_$n.oc: index N is out of bounds ($backend)"
      PASS=$((PASS + 1))
    else
      echo "  [FAIL] big_$n.oc ($backend) printed: $got"
      exit 1
    fi
    TOTAL=$((TOTAL + 1))
    got="$({ "$OCC" run "$WORK/null_$n.oc" --backend "$backend" 2>&1 || true; } | tr '\n' ' ')"
    if [ "$got" = "panic: null pointer dereference " ]; then
      echo "  [PASS] null_$n.oc: null dereference ($backend)"
      PASS=$((PASS + 1))
    else
      echo "  [FAIL] null_$n.oc ($backend) printed: $got"
      exit 1
    fi
  done
done
rm -rf "$WORK"

echo "=== Top-level constants written as a cast (#193) ==="
# `let N: usize = (4096).as(usize);` failed to compile on C (a checked cast at file scope) and
# was 0 on native. The cast is folded to its literal, checked like `.as` would be at run time.
WORK="$(mktemp -d)"
cat > "$WORK/const_casts.oc" <<'OC'
enum Color { Red, Green, Blue }
let N: usize = (4096).as(usize);
let M: u8 = (200).as(u8);
let F: f32 = (0.5).as(f32);
let K = (3000000000).as(u32);
let NEG: i8 = (-128).as(i8);
let NESTED: u16 = ((65535).as(u64)).as(u16);
let D: f64 = (2).as(f64);
let H: u32 = (0xff).as(u32);
let P: *u64 = (0).as(*u64);
let C: Color = Color.Blue;
fn main() { print(N); print(M); print(F); print(K); print(NEG); print(NESTED); print(D); print(H); print(P.as(usize)); print(C.as(u32)); }
OC
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  got="$({ "$OCC" run "$WORK/const_casts.oc" --backend "$backend" 2>&1 || true; } | tr '\n' ' ')"
  if [ "$got" = "4096 200 0.500000 3000000000 -128 65535 2.000000 255 0 2 " ]; then
    echo "  [PASS] const_casts.oc ($backend)"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] const_casts.oc ($backend) printed: $got"
    exit 1
  fi
done
i=0
for bad in "let X: u8 = (300).as(u8);" "let X: u8 = (-1).as(u8);" "let X: i32 = (2.5).as(i32);" "let X: u16 = ((70000).as(u64)).as(u16);"; do
  i=$((i + 1))
  printf '%s\nfn main() { print(X); }\n' "$bad" > "$WORK/bad_$i.oc"
  TOTAL=$((TOTAL + 1))
  got="$({ "$OCC" check "$WORK/bad_$i.oc" 2>&1 || true; } | head -n 1)"
  if grep -qF "cannot be cast to" <<<"$got"; then
    echo "  [PASS] $bad rejected"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $bad printed: $got"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== main: only the parameters and results the system knows ==="
WORK="$(mktemp -d)"
# The native backend accepted any signature: s was a string over whatever the registers held.
while IFS='|' read -r want src; do
  printf '%s\n' "$src" > "$WORK/m.oc"
  for backend in c native; do
    TOTAL=$((TOTAL + 1))
    got="$({ "$OCC" run "$WORK/m.oc" --backend "$backend" 2>&1 || true; } | sed 's/.*error: //' | tr '\n' ' ')"
    if [ "$got" = "$want " ]; then
      echo "  [PASS] ${src%%\{*}($backend): $want"
      PASS=$((PASS + 1))
    else
      echo "  [FAIL] $src ($backend) printed: $got"
      exit 1
    fi
  done
done <<'MAINS'
1|fn main(n: i32) { print(n); }
1|fn main(n: i32, words: *mut *u8) { print(n); }
1|fn main(n: i32, words: * * u8) { print(n); }
7|fn main() -> i64 { print(7); return 0; }
main takes no parameters, or (argc: i32, argv: **u8)|fn main(s: string) { print(s.len); print(s[100]); }
main takes no parameters, or (argc: i32, argv: **u8)|fn main(n: i32, v: **u8, s: string) { print(s.len); }
main takes no parameters, or (argc: i32, argv: **u8)|fn main(n: i32, v: *u8) { print(n); }
main takes no parameters, or (argc: i32, argv: **u8)|fn main(n: i64) { print(n); }
main returns nothing or an integer, the exit status of the program|fn main() -> string { return "x"; }
main returns nothing or an integer, the exit status of the program|fn main() -> f64 { return 2.5; }
MAINS
rm -rf "$WORK"

echo "=== std/sys: loaded with every native program, so it takes no name a program may use ==="
TOTAL=$((TOTAL + 1))
got="$(grep -HnE '^(extern |unsafe )*(fn|struct|enum|let) ' std/sys/*.oc | grep -vE ' (fn|struct|enum|let) __|:(fn|struct|enum|let) __' || true)"
if [ -z "$got" ]; then
  echo "  [PASS] every name in std/sys starts with __"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] names in std/sys without __:"
  echo "$got"
  exit 1
fi

echo "=== Native: a loop with more than 1,024 break statements ==="
TOTAL=$((TOTAL + 1))
WORK="$(mktemp -d)"
# Breaks past the 1,024th of a function were not recorded, so they jumped to the next
# instruction instead of leaving the loop.
python3 -c '
import sys
with open(sys.argv[1], "w") as f:
    f.write("fn find(x: i64) -> i64 {\n    let mut i: i64 = 0;\n    while i < 10 {\n")
    f.write("".join("        if x == %d { break; }\n" % (k + 100) for k in range(1100)))
    f.write("        i = i + 1;\n    }\n    return i;\n}\n")
    f.write("fn main() {\n    print(find(100));\n    print(find(1150));\n    print(find(1199));\n    print(find(5));\n}\n")
' "$WORK/brk.oc"
got="$("$OCC" run "$WORK/brk.oc" --backend native 2>&1 | tr '\n' ' ' || true)"
if [ "$got" = "0 0 0 10 " ]; then
  echo "  [PASS] 1,100 breaks in one loop each leave it"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] 1,100 breaks in one loop printed: $got"
  exit 1
fi
rm -rf "$WORK"

echo "=== A program too large for the syntax-tree arena is an error, never a silent exit ==="
TOTAL=$((TOTAL + 1))
WORK="$(mktemp -d)"
# The arena is sized to the source; nothing but sums of one-letter names needs more than that.
python3 -c '
import sys
for k in (1, 2):
    open(sys.argv[1] + "/m%d.oc" % k, "w").write("pub fn m%d() {\n    let mut t: i64 = 0;\n" % k + ("t=" + "+".join(["t"] * 250) + ";\n") * 4000 + "}\n")
open(sys.argv[1] + "/big.oc", "w").write("import \"m1.oc\";\nimport \"m2.oc\";\nfn main() { m1(); m2(); }\n")
' "$WORK"
got="$({ "$OCC" check "$WORK/big.oc" --backend native 2>&1 || true; })"
if [ "$got" = "error: compiler limit: the program's syntax tree does not fit the compiler's arena (64 MiB and 64 bytes per byte of source)" ]; then
  echo "  [PASS] 4 MB of t+t+t+...: a compiler-limit error"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] 4 MB of t+t+t+... printed: ${got:0:500}"
  exit 1
fi
rm -rf "$WORK"

echo "=== A parse error in a struct's fields is one error, not a full arena ==="
WORK="$(mktemp -d)"
# The field loop did not advance past a token no field starts with: it allocated nodes until
# the arena was full and then reported a compiler limit as well.
for src in 'struct P { in: i64 }' 'struct P { x: i64 3 }' 'struct S<T 3> { x: T }'; do
  TOTAL=$((TOTAL + 1))
  printf '%s\nfn main() { }\n' "$src" > "$WORK/p.oc"
  got="$("$OCC" check "$WORK/p.oc" 2>&1 || true)"
  if [ "$(printf '%s\n' "$got" | grep -c 'parse error:')" = 1 ] && [ "$(printf '%s\n' "$got" | tail -1)" = "compilation aborted due to parse errors" ]; then
    echo "  [PASS] $src: one parse error"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $src printed: $got"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== [1/4] + [2/4] Compile-Time Rejection and Runtime Trap Probes (C & Native Backends) ==="
probe_log="$(mktemp)"
if ! "$ROOT/tests/run_probe_lists.sh" "$OCC" | tee "$probe_log"; then
  rm -f "$probe_log"
  exit 1
fi
n=$(grep -c '\[PASS\]' "$probe_log" || true)
TOTAL=$((TOTAL + n))
PASS=$((PASS + n))
rm -f "$probe_log"

echo "=== --fp-trap: NaN / infinity results are IEEE values by default, a panic on request ==="
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/probes/probe_fp_trap.oc" -o /tmp/oc_probe_bin --backend "$backend" >/dev/null
  plain="$(/tmp/oc_probe_bin 2>&1)"
  "$OCC" build "$ROOT/tests/probes/probe_fp_trap.oc" -o /tmp/oc_probe_bin --backend "$backend" --fp-trap >/dev/null
  set +e
  trapped="$(/tmp/oc_probe_bin 2>&1)"
  RC=$?
  set -e
  rm -f /tmp/oc_probe_bin
  if [ "$plain" = "inf" ] && [ "$RC" -ne 0 ] && [ "$trapped" = "panic: floating-point result is NaN or infinite at $ROOT/tests/probes/probe_fp_trap.oc:5:22" ]; then
    echo "  [PASS] probe_fp_trap.oc (--backend $backend): prints inf by default, panics with --fp-trap at the division"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] probe_fp_trap.oc (--backend $backend): default printed '$plain'; --fp-trap exit $RC, printed '$trapped'"
    exit 1
  fi
done

echo "=== --panic-loc: a panic names the statement it happened in, on request ==="
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/probes/probe_panic_loc.oc" -o /tmp/oc_probe_bin --backend "$backend" >/dev/null
  set +e
  plain="$(/tmp/oc_probe_bin 2>&1 >/dev/null)"
  set -e
  "$OCC" build "$ROOT/tests/probes/probe_panic_loc.oc" -o /tmp/oc_probe_bin --backend "$backend" --panic-loc >/dev/null
  set +e
  located="$(/tmp/oc_probe_bin 2>&1 >/dev/null)"
  RC=$?
  set -e
  rm -f /tmp/oc_probe_bin
  if [ "$plain" = "panic: slice index out of bounds" ] && [ "$RC" -ne 0 ] && [ "$located" = "panic: slice index out of bounds at $ROOT/tests/probes/probe_panic_loc.oc:9:9" ]; then
    echo "  [PASS] probe_panic_loc.oc (--backend $backend): plain panic by default, the statement with --panic-loc"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] probe_panic_loc.oc (--backend $backend): default printed '$plain'; --panic-loc exit $RC, printed '$located'"
    exit 1
  fi
done

echo "=== --arena-poison: memory given up by arena_reset faults when used ==="
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/probes/probe_arena_poison.oc" -o /tmp/oc_probe_bin --backend "$backend" >/dev/null
  plain="$(/tmp/oc_probe_bin 2>&1 | tr '\n' ' ')"
  "$OCC" build "$ROOT/tests/probes/probe_arena_poison.oc" -o /tmp/oc_probe_bin --backend "$backend" --arena-poison >/dev/null
  set +e
  poisoned="$(/tmp/oc_probe_bin 2>/dev/null | tr '\n' ' ')"
  RC=${PIPESTATUS[0]}
  set -e
  rm -f /tmp/oc_probe_bin
  # 139 = killed by SIGSEGV: the dangling read hit the protected pages.
  if [ "$plain" = "42 7 7 " ] && [ "$RC" -eq 139 ] && [ "$poisoned" = "42 7 " ]; then
    echo "  [PASS] probe_arena_poison.oc (--backend $backend): reads reused memory by default, faults with --arena-poison"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] probe_arena_poison.oc (--backend $backend): default printed '$plain'; --arena-poison exit $RC, printed '$poisoned'"
    exit 1
  fi
done

echo "=== Native backend limits & >32B struct parity ==="
WORK="$(mktemp -d)"
cp "$ROOT/tests/probes/probe_native_big_struct_return.oc" "$ROOT/tests/probes/probe_native_big_struct_copy.oc" "$WORK/"
{ echo 'fn main() {'; for b in 0 1 2 3 4; do echo '    {'; s=$((b*420)); e=$((s+419)); for i in $(seq $s $e); do echo "        let v$i: i64 = $i;"; done; if [ "$b" = "4" ]; then echo '        print(v2048);'; fi; echo '    }'; done; echo '}'; } > "$WORK/vars.oc"
{ for i in $(seq 0 2055); do echo "let C$i: i64 = $i;"; done; echo 'fn main() { print(C2048); }'; } > "$WORK/consts.oc"
{ for i in $(seq 0 512); do echo "struct S$i { x: i64 }"; done; echo 'fn main() { let s: S512 = S512 { x: 512 }; print(s.x); }'; } > "$WORK/structs.oc"
{ echo 'import "std/mem.oc"; fn main() { let mut a: Arena = arena_init(64); let s: []i64 = arena_slice<i64>(&mut a, 2);'
  for i in $(seq 0 99); do echo "let mut v$i: i64 = $i;"; done
  for i in $(seq 0 899); do echo "if v$((i % 100)) > $i { let t: i64 = $i; v$((i % 100)) = t; }"; done
  echo 'print(s.len + 898); }'; } > "$WORK/branches.oc" # needs all the memory that the checker counts on
for entry in "consts.oc|2048" "structs.oc|512" "branches.oc|900"; do # sized to the program since 1.1.9
  IFS='|' read -r f want <<<"$entry"
  for backend in c native; do
    TOTAL=$((TOTAL + 1))
    got="$("$OCC" run "$WORK/$f" --backend "$backend" 2>&1 || true)"
    if [ "$got" = "$want" ]; then
      echo "  [PASS] $f: more than $want of them ($backend)"
      PASS=$((PASS + 1))
    else
      echo "  [FAIL] $f ($backend) printed: $got"
      exit 1
    fi
  done
done
for entry in "vars.oc|2048|too many variables in one function (2048)"; do
  IFS='|' read -r f want_c want_err <<<"$entry"
  TOTAL=$((TOTAL + 1))
  got_c="$("$OCC" run "$WORK/$f" --backend c 2>&1)"
  if out="$("$OCC" build "$WORK/$f" -o "$WORK/bin" --backend native 2>&1)"; then
    echo "  [FAIL] $f: the native backend compiled past its limit"
    exit 1
  elif [ "$got_c" = "$want_c" ] && grep -qF -- "$want_err" <<<"$out"; then
    echo "  [PASS] $f: C backend prints $want_c; native backend reports: $want_err"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $f: C printed '$got_c', native said: $out"
    exit 1
  fi
done
for pf in probe_native_big_struct_return.oc probe_native_big_struct_copy.oc; do
  TOTAL=$((TOTAL + 1))
  got_c="$("$OCC" run "$WORK/$pf" --backend c 2>&1)"
  got_n="$("$OCC" run "$WORK/$pf" --backend native 2>&1)"
  if [ "$got_c" = "5" ] && [ "$got_n" = "5" ]; then
    echo "  [PASS] $pf: C and native backends both print 5"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $pf: C='$got_c' native='$got_n'"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== [3/4] Positive Examples Verification (C & Native Backends): build and run ==="
examples_log="$(mktemp)"
if ! "$ROOT/tests/run_examples.sh" "$OCC" | tee "$examples_log"; then
  rm -f "$examples_log"
  exit 1
fi
n=$(grep -c '\[PASS\]' "$examples_log" || true)
TOTAL=$((TOTAL + n))
PASS=$((PASS + n))
rm -f "$examples_log"

echo "=== Backend Parity: C and Native Output Must Match ==="
parity_log="$(mktemp)"
o2_log="$(mktemp)"
"$ROOT/tests/run_parity.sh" "$OCC" c-O2 >"$o2_log" 2>&1 & # at the same time: it takes as long again
o2=$!
if ! "$ROOT/tests/run_parity.sh" "$OCC" | tee "$parity_log"; then
  rm -f "$parity_log" "$o2_log"
  exit 1
fi
echo "=== The C backend with -O2 (#275) ==="
if ! wait "$o2"; then
  grep -A8 '\[FAIL\]' "$o2_log" || cat "$o2_log"
  exit 1
fi
tail -1 "$o2_log"
n=$(cat "$parity_log" "$o2_log" | grep -c '\[PASS\]' || true)
TOTAL=$((TOTAL + n))
PASS=$((PASS + n))
rm -f "$parity_log" "$o2_log"

echo "=== print finishes a write that a signal interrupts or shortens (#139) ==="
WORK="$(mktemp -d)"
for backend in c native; do
  "$OCC" build "$ROOT/tests/print_writes.oc" -o "$WORK/print_writes" --backend "$backend" >/dev/null
  "$WORK/print_writes" > "$WORK/want"
  for mode in eintr short; do
    TOTAL=$((TOTAL + 1))
    n=1
    while :; do
      rc=0
      python3 "$ROOT/tests/inject_write.py" "$WORK/print_writes" "$n" "$mode" > "$WORK/got" || rc=$?
      [ "$rc" = 2 ] && break # the program made fewer than n writes
      if [ "$rc" != 0 ] || ! cmp -s "$WORK/got" "$WORK/want"; then
        echo "  [FAIL] print_writes.oc (--backend $backend): write $n with $mode (exit $rc) printed:"
        cat "$WORK/got"
        exit 1
      fi
      n=$((n + 1))
    done
    if [ "$n" -le 7 ]; then
      echo "  [FAIL] print_writes.oc (--backend $backend): only $((n - 1)) writes injected ($mode)"
      exit 1
    fi
    echo "  [PASS] print_writes.oc (--backend $backend): each of $((n - 1)) writes hit by $mode, all output kept"
    PASS=$((PASS + 1))
  done
done
rm -rf "$WORK"

echo "=== Values used as what they are not: native took them for numbers and addresses ==="
WORK="$(mktemp -d)"
TOTAL=$((TOTAL + 1))
n=0
while IFS='|' read -r stmt want; do
  n=$((n + 1))
  printf 'import "std/mem.oc";\nstruct P { a: i64, b: [2]i64 }\nstruct Fake { ptr: *mut u8, len: usize }\nfn at<T>(x: T) { print(x[1] == 1); }\nfn sys(p: *u8) { }\nfn same<T>(v: []T) -> []T { return v; }\nstruct W<T> { v: T }\nfn wrap<A, T>(n: A, v: T) -> W<T> { return W<T> { v: v }; }\nfn some<A, T>(n: A, v: []T) -> []T { return v; }\nfn main() {\n    let mut n: i64 = 4096; let f: f64 = 1.5; let s: string = "abc"; let mut u: u8 = 7;\n    let mut p: P = P { a: 1, b: [1, 2] }; let mut m: [4]u8 = [0]; let b: MutBytes = bytes_from_array(&mut m);\n    %s\n}\n' "$stmt" > "$WORK/kind.oc"
  got="$("$OCC" check "$WORK/kind.oc" 2>&1 || true)"
  if ! grep -qF "error: $want" <<<"$got"; then
    echo "  [FAIL] $stmt: expected '$want', got: $got"
    exit 1
  fi
done <<'CASES'
n[0] = 7;|cannot index a value of type i64: only strings, arrays and slices have elements
print(n[0] == 7);|cannot index a value of type i64
p.a[8] = 7;|cannot index a value of type i64
p[1] = 7;|cannot index a value of type P
at(n);|cannot index a value of type i64
print(b[1]);|cannot index a value of type MutBytes: use bytes_view, bytes_sub, bytes_get or bytes_set
let t: string = n[0..64];|cannot slice a value of type i64
let t: string = Fake { ptr: &mut u, len: 1000 }[0..64];|cannot slice a value of type Fake
let t: string = b[0..64];|cannot slice a value of type MutBytes
let t: string = (&u)[0..64];|cannot slice a raw pointer (*u8)
let t = some(n + 1, p.b[..]); t[9] = 1;|cannot index a []i64 from a call without type arguments: write them, as in f<i32>(...), or declare the variable's type
let t = some(n + 1, p.b[..]); let q: []i64 = t[0..1];|cannot slice a []i64 from a call without type arguments
let w = wrap(n + 1, p); let q: *i64 = w.v.b[0..1];|cannot slice a [2]i64 from a call without type arguments
let q = &s[50]; print(*q);|cannot take the address of a byte in a string
*n = 7;|'*' needs a pointer, not i64
print(*f);|'*' needs a pointer, not f64
print((*p).a);|'*' needs a pointer, not P
print(*s);|'*' needs a pointer, not string
let q: *i64 = s;|expected *i64, got string in a variable initializer
sys(s);|expected *u8, got string in a function argument (its pointer is s.ptr)
let y = -s;|'-' is not defined for string
let y = -(&u);|'-' is defined for numbers only, not for
print(~f);|'~' is defined for integers only, not for f64
print(!p);|'!' is not defined for P
if s { print(1); }|a condition must be a bool, not string
if n { print(1); }|a condition must be a bool, not i64 (compare it, e.g. x != 0)
if n == 1 { } else if &u { print(1); }|a condition must be a bool, not *u8 (compare it, e.g. x != 0)
while f { print(1); }|a condition must be a bool, not f64
while 1 { print(1); }|a condition must be a bool (compare it, e.g. x != 0)
while p.b[0..] { print(1); }|a condition must be a bool, not []i64
let y = p.b + 1;|'+' is not defined for [2]i64
print(p.b == p.b);|'==' is not defined for [2]i64
print(f < s.ptr);|'<' is not defined for *u8
P { a: 1, b: [1, 2] }.a = 7;|cannot write into the result of a call or operation
n.as(i64) = 7;|cannot write into the result of a call or operation
p.b[0..][0].as(i64) = 7;|cannot write into the result of a call or operation
CASES
echo "  [PASS] $n statements rejected"
PASS=$((PASS + 1))
rm -rf "$WORK"

echo "=== Deep nesting ends in an error that names the limit, not in a stack overflow (#187) ==="
WORK="$(mktemp -d)"
python3 -c '
import sys
def w(name, head, inner, tail):
    open(sys.argv[1] + "/" + name, "w").write("enum E { A, B }\nfn f(x: i32, e: E) -> i32 {\n    let mut r: i32 = 0;\n" + head + inner + tail + "\n    return r;\n}\nfn main() { print(f(500, E.A)); }\n")
kinds = [("if x > 0 {\n", "}"), ("if x == 0 { } else {\n", "}"), ("match e { A => {\n", "} B => { } }"), ("unsafe {\n", "}"), ("{\n", "}")]
for n in (200, 201, 5000):
    for i, (a, b) in enumerate(kinds): w("%d_%d.oc" % (i, n), a * n, "r = 1;", b * n)
    w("mixed_%d.oc" % n, "".join(kinds[i % 5][0] for i in range(n)), "r = 1;", "".join(kinds[i % 5][1] for i in reversed(range(n))))
for n in (5000, 5001):
    w("chain_%d.oc" % n, "if x == 0 { r = 2; }", "".join("\nelse if x == %d { r = 3; }" % i for i in range(1, n)), "\nelse if x > 1 { r = 4; } else { r = 5; }")
' "$WORK"
# The compiler compiled by itself, without optimization, needs the most stack.
"$OCC" build "$ROOT/compiler/main.oc" -o "$WORK/occ_self" >/dev/null
for t in "$WORK"/*.oc; do
  name="$(basename "$t" .oc)"
  for backend in c native; do
    TOTAL=$((TOTAL + 1))
    case "$name" in
      *_200) want=1 ;;
      chain_5000) want=3 ;;
      chain_*) want="$t:5005:6: error: compiler limit: more than 5000 else if in one chain" ;;
      *) want="$t:205:1: error: compiler limit: statements nested more than 200 deep" ;;
    esac
    got="$("$WORK/occ_self" run "$t" --backend "$backend" 2>&1 || true)"
    if [ "$got" != "$want" ] && ! { [ "${#want}" -gt 1 ] && [[ "$got" == "$want"* ]]; }; then
      echo "  [FAIL] $name.oc (--backend $backend): expected '$want', got: $(head -c 300 <<<"$got")"
      exit 1
    fi
    PASS=$((PASS + 1))
  done
done
echo "  [PASS] 200 levels and a chain of 5000 build and run, one more is an error that says so"
rm -rf "$WORK"

echo "=== A store through a pointer that may lead to a variable that lives longer ==="
WORK="$(mktemp -d)"
TOTAL=$((TOTAL + 1))
n=0
NULL='(0).as(*mut Node)'
HEAD='import "std/mem.oc";
struct Node { v: *u8, next: *mut Node }
struct Slot { q: *mut *u8 }
fn put(n: *mut Node, v: *u8) { n.v = v; }
fn last(l: *mut Node) -> *mut Node { let mut c: *mut Node = l; while c.next != '$NULL' { c = c.next; } return c; }'
while IFS='|' read -r func body; do
  n=$((n + 1))
  # outer outlives y and what is in a; head, in the inner block, leads to it.
  printf '%s\n%s\nfn main() {\n    let d: u8 = 1;\n    let mut outer: Node = Node { v: &d, next: %s };\n    if d == 1 {\n        let y: u8 = 5;\n        let mut a: Arena = arena_init(4096);\n        let mut head: Node = Node { v: &d, next: &mut outer };\n        %s\n        arena_deinit(&mut a);\n    }\n    print(*outer.v);\n}\n' "$HEAD" "${func//NULL/$NULL}" "$NULL" "${body//NULL/$NULL}" > "$WORK/walk.oc"
  got="$("$OCC" check "$WORK/walk.oc" 2>&1 || true)"
  if ! grep -q "error: \(borrowed pointer escapes\|borrowed argument\|cross-arena escape\|use-after-free\)" <<<"$got"; then
    echo "  [FAIL] $func $body: expected an error about outer, got: $got"
    exit 1
  fi
done <<'WAYS'
fn add(l: *mut Node, v: *u8) { let mut c: *mut Node = l; while c.next != NULL { c = c.next; } c.v = v; }|add(&mut head, &y);
fn next_of(o: *mut *mut Node, l: *mut Node) { *o = l.next; }|let mut e: Node = Node { v: &d, next: NULL }; let mut q: *mut Node = &mut e; next_of(&mut q, &mut head); q.v = &y;
fn skip(p: *mut *mut Node) { *p = (*p).next; }|let mut c: *mut Node = &mut head; skip(&mut c); c.v = &y;
fn skip(p: *mut *mut Node) { *p = (*p).next; } fn end(p: *mut *mut Node) { while (*p).next != NULL { skip(p); } }|let mut c: *mut Node = &mut head; end(&mut c); put(c, &y);
fn skip(p: *mut *mut Node) { *p = (*p).next; } fn add(l: *mut Node, v: *u8) { let mut h: Node = Node { v: v, next: l }; let mut c: *mut Node = &mut h; skip(&mut c); c.v = v; }|add(&mut outer, &y);
fn skip(p: *mut *mut Node) { *p = (*p).next; }|let p: *mut u8 = arena_new<u8>(&mut a); let mut c: *mut Node = &mut head; skip(&mut c); c.v = p;
fn add(l: *mut Node, v: *u8) { let mut c: *mut Node = l; if l.next != NULL { c = l.next; } let h = &mut c.v; *h = v; }|add(&mut head, &y);
fn add(l: *mut Node, v: *u8) { let c: *mut Node = last(l); c.v = v; }|add(&mut head, &y);
fn add(l: *mut Node, v: *u8) { let mut c: *mut Node = l; c = l.next; put(c, v); }|add(&mut head, &y);
fn add(l: *mut Node, v: *u8) { l = l.next; l.v = v; }|add(&mut head, &y);
fn set(o: *mut *u8, s: *Slot, v: *u8) { let mut w: *mut *u8 = o; if *v > 1 { w = s.q; } *w = v; }|let mut i: *u8 = &d; let s: Slot = Slot { q: &mut outer.v }; set(&mut i, &s, &y);
fn set(o: *mut *u8, s: *Slot, v: *u8) { if *v == 1 { let w: *mut *u8 = o; *w = v; } if *v > 1 { let w = s.q; *w = v; } }|let mut i: *u8 = &d; let s: Slot = Slot { q: &mut outer.v }; set(&mut i, &s, &y);
fn set(o: *mut *u8, s: *Slot, v: *u8) { if *v > 0 { let w = *v > 1; let _ = w; } if *v > 1 { let w = s.q; *w = v; } }|let mut i: *u8 = &d; let s: Slot = Slot { q: &mut outer.v }; set(&mut i, &s, &y);
fn set(o: *mut *u8, s: *Slot, v: *u8) { let n: u8 = 1; if *v > 0 { let w = &n; let _ = w; } if *v > 1 { let w: *mut *u8 = s.q; *w = v; } }|let mut i: *u8 = &d; let s: Slot = Slot { q: &mut outer.v }; set(&mut i, &s, &y);
|let mut c: *mut Node = &mut head; while c.next != NULL { c = c.next; } c.v = &y;
|let mut c: *mut Node = &mut head; if y > 1 { c = c.next; } c.v = &y;
|let mut c: *mut Node = &mut head; if y > 1 { c = c.next; } put(c, &y);
fn set(o: *mut *u8, v: *u8) { *o = v; }|let mut c: *mut Node = &mut head; if y > 1 { c = c.next; } set(&mut c.v, &y);
fn new(l: *mut Node, a: *mut Arena) { l.v = arena_new<u8>(a); }|new(&mut outer, &mut a);
fn new(l: *mut Node, a: *mut Arena) { l.v = arena_new<u8>(a); }|new(head.next, &mut a);
fn new(l: *mut Node, a: *mut Arena) { l.next.v = arena_new<u8>(a); }|new(&mut head, &mut a);
fn new(l: *mut Node, a: *mut Arena) { let mut c: *mut Node = l; while c.next != NULL { c = c.next; } c.v = arena_new<u8>(a); }|new(&mut head, &mut a);
fn new(l: *mut Node) { let mut b: Arena = arena_init(4096); fill(l, &mut b); arena_deinit(&mut b); } fn fill(l: *mut Node, a: *mut Arena) { l.v = arena_new<u8>(a); }|new(&mut outer);
fn new(l: *mut Node) { let mut b: Arena = arena_init(4096); let p: *mut u8 = arena_new<u8>(&mut b); put(l, p); arena_deinit(&mut b); }|new(&mut outer);
fn new(l: *mut Node) { let mut b: Arena = arena_init(4096); let p: *mut u8 = arena_new<u8>(&mut b); put(l.next, p); arena_deinit(&mut b); }|new(&mut head);
|let p: *mut u8 = arena_new<u8>(&mut a); let mut c: *mut Node = &mut head; if y > 1 { c = c.next; } c.v = p;
|let p: *mut u8 = arena_new<u8>(&mut a); let mut c: *mut Node = &mut head; if y > 1 { c = c.next; } put(c, p);
WAYS
echo "  [PASS] $n programs rejected"
PASS=$((PASS + 1))
rm -rf "$WORK"

echo "=== External input that a function stores behind the pointer it gets reaches a command ==="
WORK="$(mktemp -d)"
TOTAL=$((TOTAL + 1))
n=0
NULL='(0).as(*mut Node)'
HEAD='import "std/os.oc";
extern fn system(cmd: string) -> i32;
struct Node { s: string, next: *mut Node }
struct Buf { b: [16]u8, next: *mut Buf }
struct Two { l: *mut Node, r: *mut Node }
fn put(l: *mut Node, v: string) { l.s = v; }
fn set(o: *mut string, v: string) { *o = v; }
fn last(l: *mut Node) -> *mut Node { let mut c: *mut Node = l; while c.next != '$NULL' { c = c.next; } return c; }'
while IFS='|' read -r want func body sink; do
  n=$((n + 1))
  printf '%s\n%s\nfn main() {\n    let mut other: Node = Node { s: "ls", next: %s };\n    let mut outer: Node = Node { s: "ls", next: %s };\n    let mut head: Node = Node { s: "ls", next: &mut outer };\n    let mut b2: Buf = Buf { b: [65], next: (0).as(*mut Buf) };\n    let mut b1: Buf = Buf { b: [65], next: &mut b2 };\n    let input: string = arg_at(1);\n    %s\n    unsafe { let _r: i32 = system(%s); }\n}\n' "$HEAD" "${func//NULL/$NULL}" "$NULL" "$NULL" "$body" "$sink" > "$WORK/taint.oc"
  got="$("$OCC" check "$WORK/taint.oc" 2>&1 || true)"
  if { [ "$want" = bad ] && ! grep -q "tainted external input passed to command sink" <<<"$got"; } || { [ "$want" = ok ] && [ -n "$got" ]; }; then
    echo "  [FAIL] $func $body $sink: expected it to be $want, got: $got"
    exit 1
  fi
done <<'WAYS'
bad|fn f(l: *mut Node, v: string) { l.next.s = v; }|f(&mut head, input);|outer.s
bad|fn f(l: *mut Node, v: string) { let mut c = l; while c.next != NULL { c = c.next; } c.s = v; }|f(&mut head, input);|outer.s
bad|fn f(l: *mut Node, v: string) { let c = last(l); c.s = v; }|f(&mut head, input);|outer.s
bad|fn f(l: *mut Node, v: string) { last(l).s = v; }|f(&mut head, input);|outer.s
bad|fn f(l: *mut Node, v: string) { put(l.next, v); }|f(&mut head, input);|outer.s
bad|fn f(l: *mut Node, v: string) { set(&mut l.next.s, v); }|f(&mut head, input);|outer.s
bad|fn f(l: *mut Node, v: string) { l = l.next; l.s = v; }|f(&mut head, input);|outer.s
bad|fn f(l: *mut Node, v: string) { if l.next != NULL { f(l.next, v); } else { l.s = v; } }|f(&mut head, input);|outer.s
bad|fn f(l: *mut Node) { l.next.s = arg_at(1); }|f(&mut head);|outer.s
bad|fn f(t: Two, v: string) { t.r.s = v; }|f(Two { l: &mut other, r: &mut outer }, input);|outer.s
bad|fn f(p: []*mut Node, v: string) { p[1].s = v; }|let q: [2]*mut Node = [&mut other, &mut outer]; f(q[..], input);|outer.s
bad|fn f(b: *mut Buf, v: string) { let mut i: usize = 0; while i < v.len && i < 16 { b.next.b[i] = v[i]; i = i + 1; } }|f(&mut b1, input);|b2.b[..]
bad|fn f(t: *mut Two, l: *mut Node) { t.r = l.next; }|let mut t: Two = Two { l: &mut other, r: &mut other }; f(&mut t, &mut head); t.r.s = input;|outer.s
bad|fn f(o: *mut *mut Node, l: *mut Node) { *o = l.next; }|let mut q: *mut Node = &mut other; f(&mut q, &mut head); q.s = input;|outer.s
bad|fn f(p: *mut *mut Node) { *p = (*p).next; }|let mut q: *mut Node = &mut head; f(&mut q); q.s = input;|outer.s
bad|fn f(t: *mut Two) { t.r = t.r.next; }|let mut t: Two = Two { l: &mut other, r: &mut head }; f(&mut t); t.r.s = input;|outer.s
bad|extern fn fill(b: *mut u8, n: usize) -> i32; fn f(b: *mut Buf, v: string) { b.b[0] = v[0]; unsafe { let _ = fill(&mut b.next.b[0], 2); } }|f(&mut b1, input);|b2.b[..]
ok|extern fn sys_write(fd: i32, b: *u8, n: usize) -> i64; fn f(b: *mut Buf, v: string) { b.b[0] = v[0]; unsafe { let _ = sys_write(1, &b.next.b[0], 2); } }|f(&mut b1, input);|b2.b[..]
ok||put(&mut head, input);|outer.s
ok|fn f(p: *mut *mut Node) { *p = (*p).next; }|let mut q: *mut Node = &mut head; q.s = input; f(&mut q);|outer.s
ok|fn f(l: *mut Node, v: string) { l.next.s = v; }|f(&mut head, input);|other.s
ok|fn f(l: *mut Node, v: string) { l.next.s = v; }|f(&mut head, "ls");|outer.s
ok|fn f(l: *mut Node, v: string) -> bool { l.s = v; return l.next.s.len > 1; }|let _ = f(&mut head, input);|outer.s
ok|fn f(b: *mut Buf, v: string) { let mut i: usize = 0; while i < v.len && i < 16 { b.next.b[i] = v[i]; i = i + 1; } }|f(&mut b1, input);|outer.s
WAYS
echo "  [PASS] $n programs, the 17 dangerous ones rejected"
PASS=$((PASS + 1))
rm -rf "$WORK"

echo "=== A called function stores memory of an arena that its caller frees ==="
WORK="$(mktemp -d)"
TOTAL=$((TOTAL + 1))
n=0
bad=0
HEAD='import "std/mem.oc";
import "std/str.oc";
struct Node { v: i64, next: *mut Node }
struct Reg { first: *mut Node, name: string, deep: *mut Reg }
struct Box { n: *mut Node, r: *mut Reg }
struct Doc { a: Arena, root: *mut Node }
struct Text { s: string }
struct Work { r: *mut Reg, tmp: *mut Arena, names: []string }
fn one(r: *mut Reg, n: *mut Node) { r.first = n; }
fn two(r: *mut Reg, n: *mut Node) { r.deep.first = n; }
fn walk(r: *mut Reg, n: *mut Node) { let mut c = r; while c.deep != (0).as(*mut Reg) { c = c.deep; } c.first = n; }
fn two_next(r: *mut Reg, n: *mut Node) { r.deep.first = n.next; }
fn two_box(r: *mut Reg, b: *Box) { r.deep.first = b.n; }
fn box_self(b: Box) { b.r.first = b.n; }
fn two_tab(r: *mut Reg, t: []*mut Node) { r.deep.first = t[0]; }
fn mk1(r: *mut Reg, a: *mut Arena) { r.first = arena_new<Node>(a); }
fn mk2(r: *mut Reg, a: *mut Arena) { r.deep.first = arena_new<Node>(a); }
fn name1(r: *mut Reg, s: string) { r.name = s; }
fn name2(r: *mut Reg, s: string) { r.deep.name = s; }
fn text(r: *mut Reg, t: Text) { r.name = t.s; }
fn text_at(r: *mut Reg, t: *Text) { r.name = t.s; }
fn finish(r: *mut Reg, b: *StrBuf) { r.name = strbuf_to_string(b); }
fn id(n: *mut Node) -> *mut Node { return n; }
fn link(x: *mut Node, y: *mut Node) { x.next = y; }
fn build(a: *mut Arena) -> *mut Node { let x: *mut Node = arena_new<Node>(a); link(x, arena_new<Node>(a)); return x; }
fn swap_in(o: *mut *mut Node, n: *mut Node) { *o = n; }
fn put<T>(o: *mut T, v: T) { *o = v; }
fn run(w: *mut Work) { w.names[0] = str_concat(w.tmp, "a", "b"); w.r.deep.name = "fixed"; }
fn leak(w: *mut Work) { w.names[0] = str_concat(w.tmp, "a", "b"); w.r.deep.name = w.names[0]; }
fn count(r: *mut Reg, n: *mut Node) -> i64 { return r.deep.first.v + n.v; }'
while IFS='|' read -r want params body; do
  n=$((n + 1))
  printf '%s\nfn f(%s) {\n    let mut a: Arena = arena_init(4096);\n    %s\n    arena_deinit(&mut a);\n}\nfn main() { }\n' "$HEAD" "$params" "$body" > "$WORK/kept.oc"
  got="$("$OCC" check "$WORK/kept.oc" 2>&1 || true)"
  if [ "$want" = bad ]; then bad=$((bad + 1)); fi
  if { [ "$want" = bad ] && ! grep -q "error: cross-arena escape: pointer borrowed from arena" <<<"$got"; } || { [ "$want" = ok ] && [ -n "$got" ]; }; then
    echo "  [FAIL] ($params) $body: expected it to be $want, got: $got"
    exit 1
  fi
done <<'WAYS'
bad|r: *mut Reg|one(r, arena_new<Node>(&mut a));
bad|r: *mut Reg|two(r, arena_new<Node>(&mut a));
bad|r: *mut Reg|walk(r, arena_new<Node>(&mut a));
bad|r: *mut Reg|let n: *mut Node = arena_new<Node>(&mut a); two(r, n);
bad|r: *mut Reg|let n: *mut Node = arena_new<Node>(&mut a); one(r, id(n));
bad|r: *mut Reg|let t: []Node = arena_slice<Node>(&mut a, 2); one(r, &mut t[1]);
bad|r: *mut Reg|let t: []*mut Node = arena_slice<*mut Node>(&mut a, 2); t[0] = arena_new<Node>(&mut a); two(r, t[0]);
bad|r: *mut Reg|let t: []*mut Node = arena_slice<*mut Node>(&mut a, 2); t[0] = arena_new<Node>(&mut a); two_tab(r, t);
bad|r: *mut Reg|let t: [2]*mut Node = [arena_new<Node>(&mut a), r.first]; two_tab(r, t[..]);
bad|r: *mut Reg|let l: *mut Node = build(&mut a); two(r, l.next);
bad|r: *mut Reg|two_next(r, build(&mut a));
bad|r: *mut Reg|let b: Box = Box { n: arena_new<Node>(&mut a), r: r }; two(r, b.n);
bad|r: *mut Reg|let b: Box = Box { n: arena_new<Node>(&mut a), r: r }; two_box(r, &b);
bad|r: *mut Reg|let mut b: Box = Box { n: r.first, r: r }; let p: *mut Box = &mut b; p.n = arena_new<Node>(&mut a); two_box(r, &b);
bad|r: *mut Reg|box_self(Box { n: arena_new<Node>(&mut a), r: r });
bad|r: *mut Reg|let mut q: *mut Node = r.first; swap_in(&mut q, arena_new<Node>(&mut a)); two(r, q);
bad|r: *mut Reg|two(r, arena_try_new<Node>(&mut a) catch r.first);
bad|r: *mut Reg|mk1(r, &mut a);
bad|r: *mut Reg|mk2(r, &mut a);
bad|r: *mut Reg|let p: *mut Arena = &mut a; mk2(r, p);
bad|r: *mut Reg|one(r.deep, arena_new<Node>(&mut a));
bad|r: *mut Reg|let mut l: Reg = Reg { first: r.first, name: "", deep: r }; two(&mut l, arena_new<Node>(&mut a));
bad|r: *mut Reg|put<string>(&mut r.name, str_concat(&mut a, "x", "y"));
bad|r: *mut Reg|name1(r, str_concat(&mut a, "hello ", r.name));
bad|r: *mut Reg|let s: string = arena_copy(&mut a, " x"); name2(r, trim(s));
bad|r: *mut Reg|let s: string = arena_copy(&mut a, " x"); name2(r, s[1..]);
bad|r: *mut Reg|r.first = arena_new<Node>(&mut a);
bad|r: *mut Reg|let l: *mut Node = build(&mut a); let n: *mut Node = l.next; r.first = n;
bad|r: *mut Reg|let b: Text = Text { s: str_concat(&mut a, "x", "y")[1..] }; text_at(r, &b);
bad|r: *mut Reg|let b: Text = Text { s: arena_copy(&mut a, "x") }; let c: Text = Text { s: b.s }; text(r, c);
bad|r: *mut Reg|let b: Text = Text { s: arena_copy(&mut a, "x") }; let t: []string = arena_slice<string>(&mut a, 2); t[0] = b.s; name2(r, t[0]);
bad|r: *mut Reg|let mut b: StrBuf = strbuf_init(&mut a, 8); strbuf_push_str(&mut b, "x"); finish(r, &b);
bad|r: *mut Reg|let mut w: Work = Work { r: r, tmp: &mut a, names: arena_slice<string>(&mut a, 2) }; leak(&mut w);
bad|r: *mut Reg|let mut d: Doc = Doc { a: arena_init(64), root: r.first }; d.root = arena_new<Node>(&mut d.a); two(r, d.root); arena_deinit(&mut d.a);
bad|r: *mut Reg|let mut q: *mut Node = r.first; let mut i: i64 = 0; while i < 3 { two(r, q); q = arena_new<Node>(&mut a); i = i + 1; }
bad|b: Box|one(b.r, arena_new<Node>(&mut a));
bad|rs: []*mut Reg|one(rs[0], arena_new<Node>(&mut a));
bad|r: *mut Reg|let t: []*mut Reg = arena_slice<*mut Reg>(&mut a, 2); t[0] = r; one(t[0], arena_new<Node>(&mut a));
bad|r: *mut Reg, o: *mut Arena|let q: *mut Reg = arena_new<Reg>(o); r.deep = q; one(q, arena_new<Node>(&mut a));
ok|r: *mut Reg|two(r, r.first);
ok|r: *mut Reg, o: *mut Arena|two(r, arena_new<Node>(o)); mk2(r, o); name2(r, str_concat(o, "x", "y"));
ok|r: *mut Reg, o: *mut Arena|name1(r, arena_copy(o, str_concat(&mut a, "x", "y")));
ok|r: *mut Reg|let t: []*mut Node = arena_slice<*mut Node>(&mut a, 2); t[0] = r.first; t[1] = r.first.next; link(t[0], t[1]); two(r, t[1]);
ok|r: *mut Reg|let n: *mut Node = arena_new<Node>(&mut a); n.next = r.first; two(r, n.next);
ok|r: *mut Reg|let t: []*mut Node = arena_slice<*mut Node>(&mut a, 2); t[0] = r.first; let n: *mut Node = t[0]; one(r, n); r.deep.first = t[0]; r.first = n;
ok|r: *mut Reg|let t: []string = arena_slice<string>(&mut a, 2); t[0] = r.name; r.name = t[0]; name1(r, t[0]);
ok|r: *mut Reg|let t: []string = arena_slice<string>(&mut a, 2); t[0] = r.name; print(str_concat(&mut a, "x", "y")); name2(r, t[0]);
ok|r: *mut Reg|let n: *mut Node = arena_new<Node>(&mut a); let b: Box = Box { n: r.first, r: r }; two_box(r, &b); print(n.v);
ok|r: *mut Reg|print(count(r, build(&mut a)));
ok|r: *mut Reg|let mut w: Work = Work { r: r, tmp: &mut a, names: arena_slice<string>(&mut a, 2) }; run(&mut w);
ok|r: *mut Reg|let q: *mut Reg = arena_new<Reg>(&mut a); q.deep = r; one(q, arena_new<Node>(&mut a)); print(q.first.v);
ok|r: *mut Reg|let l: *mut Node = build(&mut a); link(l, l.next); print(l.v);
WAYS
echo "  [PASS] $n programs, the $bad dangerous ones rejected"
PASS=$((PASS + 1))
rm -rf "$WORK"

echo "=== Functions that write to memory of many types leave the other summaries as they are ==="
WORK="$(mktemp -d)"
TOTAL=$((TOTAL + 1))
{
  echo 'import "std/mem.oc";'
  fields=""; writes=""
  for i in $(seq 40); do echo "struct N$i { n: i64 }"; fields="$fields p$i: *mut N$i,"; writes="$writes w.p$i.n = 1;"; done
  echo "struct World {${fields%,} }"
  echo "fn w0(w: *mut World) {$writes }"
  for i in $(seq 40); do echo "fn w$i(w: *mut World) { w$((i - 1))(w); }"; done
  cat <<'OC'
struct Names { s: string }
struct Ctx { name: string, a: *mut Arena }
fn keep(list: *mut Names, c: *Ctx) { list.s = c.name; }
fn main() {
    let mut n: Names = Names { s: "" };
    if n.s.len == 0 {
        let mut a: Arena = arena_init(4096);
        let c: Ctx = Ctx { name: "x", a: &mut a };
        keep(&mut n, &c);
        arena_deinit(&mut a);
    }
    print(n.s);
}
OC
} > "$WORK/many.oc"
got="$("$OCC" check "$WORK/many.oc" 2>&1 || true)"
if [ -n "$got" ]; then
  echo "  [FAIL] expected no error, got: $got"
  exit 1
fi
echo "  [PASS] accepted"
PASS=$((PASS + 1))
rm -rf "$WORK"

echo "=== The address of a parameter dies with the call, whatever its type (#217) ==="
WORK="$(mktemp -d)"
TOTAL=$((TOTAL + 1))
n=0
while IFS= read -r way; do
  for type in i32 '*i32' '*mut i32' '**i32' string '[]i32' '*P'; do
    n=$((n + 1))
    printf 'import "std/mem.oc";\nstruct P { a: i64 }\nstruct H { p: *%s }\nfn same<T>(p: T) -> T { return p; }\nfn put(o: *mut H, v: *%s) { o.p = v; }\n%s\nfn main() { }\n' "$type" "$type" "${way//@/$type}" > "$WORK/addr.oc"
    got="$("$OCC" check "$WORK/addr.oc" 2>&1 || true)"
    if ! grep -q "error: \(cannot return reference to local stack variable\|borrowed pointer escapes\|borrowed argument 'x' does not live long enough\)" <<<"$got"; then
      echo "  [FAIL] ${way//@/$type}: expected an error about the address of x, got: $got"
      exit 1
    fi
  done
done <<'WAYS'
fn f(x: @) -> *@ { return &x; }
fn f(x: @) -> *@ { let r: *@ = &x; return r; }
fn f(x: @, d: *@, c: bool) -> *@ { let mut r: *@ = d; if c { r = &x; } return r; }
fn f(x: @) -> H { return H { p: &x }; }
fn f(x: @, d: *@) -> H { let mut h: H = H { p: d }; h.p = &x; return h; }
fn f(x: @) -> *@ { return same<*@>(&x); }
fn f(x: @, o: *mut *@) { *o = &x; }
fn f(x: @, o: *mut H) { put(o, &x); }
fn f(x: @, a: *mut Arena) -> *mut H { let h: *mut H = arena_new<H>(a); h.p = &x; return h; }
fn f(x: @) -> i64 { return (&x).as(i64); }
fn f(x: @) -> *i64 { let p: P = P { a: 1 }; let q = &p; let r = &q.a; return r; }
fn f(x: @) -> *i64 { let a: [2]i64 = [1, 2]; let s: []i64 = a[..]; let r = &s[1]; return r; }
WAYS
echo "  [PASS] $n functions rejected"
PASS=$((PASS + 1))
rm -rf "$WORK"

echo "=== Operands in order: one that prints or panics goes before the next that does ==="
WORK="$(mktemp -d)"
# Run with k arguments, the program does the k-th line. C orders none of these operands.
python3 -c '
import sys
cases = [("t = two(a[n], 7 / z);", "", "b"), ("t = two(7 / z, a[n]);", "", "d"), ("m[n] = say(5);", "5 ", "b"),
         ("m[n] = 7 / z;", "", "d"), ("g[n].v[ix(1)] = say(5);", "5 ", "b"), ("g[1].v[n] = say(5);", "5 ", "b"),
         ("w[n] = say(5);", "5 ", "b"), ("t = g[n].v[ix(1)];", "", "b"), ("t = g[ix(1)].v[n];", "1 ", "b"),
         ("t = mk(1).v[n];", "1 ", "b"), ("t = str(s[n..2], say(5));", "", "b"), ("t = s[ix(1)..n].len.as(i32) + say(5);", "1 ", "b"),
         ("casts<u8, i8>(h.as(u8), h.as(i8));", "", "cu"), ("casts<i8, u8>(h.as(i8), h.as(u8));", "", "cs"),
         ("casts<u8, E>(h.as(u8), h.as(E));", "", "cu"), ("casts<E, i8>(h.as(E), h.as(i8));", "", "ce")]
panics = {"b": "slice index out of bounds", "d": "division by zero", "cu": "invalid unsigned cast",
          "cs": "invalid signed cast", "ce": "invalid enum value"}
with open(sys.argv[1] + "/order.oc", "w") as f:
    f.write("""struct R { v: [4]i32, k: i32 }
enum E { A, B }
fn casts<T, U>(a: T, b: U) { print(0); }
fn say(x: i32) -> i32 { print(x); return x; }
fn ix(x: usize) -> usize { print(x); return x; }
fn mk(x: i32) -> R { print(x); return R { v: [1, 2, 3, 4], k: x }; }
fn two(a: i32, b: i32) -> i32 { return a + b; }
fn str(s: string, b: i32) -> i32 { return b; }
fn main(argc: i32, argv: **u8) {
    let a: [4]i32 = [1, 2, 3, 4];
    let mut m: [4]i32 = [1, 2, 3, 4];
    let mut g: [2]R = [R { v: [1, 2, 3, 4], k: 1 }, R { v: [1, 2, 3, 4], k: 1 }];
    let s: string = "abcdef";
    let w: []i32 = m[0..4];
    let z: i32 = argc / 100;
    let n: usize = 9 + z.as(usize);
    let h: i32 = 300 + z;
    let mut t: i32 = 0;
""" + "".join("    if argc == %d { %s }\n" % (i + 2, c[0]) for i, c in enumerate(cases)) + "    print(t);\n}\n")
with open(sys.argv[1] + "/want", "w") as f: f.write("".join("%spanic: %s \n" % (c[1], panics[c[2]]) for c in cases))
' "$WORK"
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$WORK/order.oc" -o "$WORK/order" --backend "$backend"
  args=""
  : > "$WORK/got"
  while read -r _; do
    args="$args x"
    { "$WORK/order" $args 2>&1 || true; } | tr -d '\r' | tr '\n' ' ' >> "$WORK/got"
    echo >> "$WORK/got"
  done < "$WORK/want"
  if cmp -s "$WORK/want" "$WORK/got"; then
    echo "  [PASS] $(wc -l < "$WORK/want" | tr -d ' ') pairs of operands ($backend)"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] operands ($backend), expected and got:"
    diff "$WORK/want" "$WORK/got" || true
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== Running out of stack panics; a large frame cannot skip into another mapping (#143) ==="
WORK="$(mktemp -d)"
# "exit code|output on one line" of a program in $WORK, on an 8 MiB stack without core dumps.
stack_run() {
  local rc=0 out
  out="$( (cd "$WORK" && ulimit -s 8192 && ulimit -c 0 && exec "./$1") 2>&1 )" || rc=$?
  printf '%s|%s' "$rc" "$(printf '%s' "$out" | tr '\n' ' ')"
}
for backend in c native; do
  for t in recursion clash frames main_frame wild_write slot_reuse; do
    "$OCC" build "$ROOT/tests/stack/$t.oc" -o "$WORK/$t" --backend "$backend" >/dev/null
  done
  head -c 33554432 /dev/zero | tr '\0' '\021' > "$WORK/map.bin"
  for check in "recursion|1|panic: stack overflow" "clash|1|mapped panic: stack overflow" "frames|0|66" "main_frame|1|panic: stack overflow" "wild_write|139|before" "slot_reuse|0|30 30 465 7"; do
    t="${check%%|*}"
    # with the C backend it is up to the C compiler: clang -O0 gives each block's locals their own place
    if [ "$t $backend" = "slot_reuse c" ]; then continue; fi
    TOTAL=$((TOTAL + 1))
    want="${check#*|}"
    got="$(stack_run "$t")"
    if [ "$got" != "$want" ]; then
      echo "  [FAIL] tests/stack/$t.oc (--backend $backend): want exit|output '$want', got '$got'"
      exit 1
    fi
    echo "  [PASS] tests/stack/$t.oc (--backend $backend): exit|output '$got'"
    PASS=$((PASS + 1))
  done
  TOTAL=$((TOTAL + 1))
  changed=$(tr -d '\021' < "$WORK/map.bin" | wc -c)
  if [ "$changed" -ne 0 ]; then
    echo "  [FAIL] tests/stack/clash.oc (--backend $backend): the frame wrote $changed bytes into the mapping below the stack"
    exit 1
  fi
  echo "  [PASS] tests/stack/clash.oc (--backend $backend): the mapping below the stack is unchanged"
  PASS=$((PASS + 1))
done
rm -rf "$WORK"

echo "=== Libraries: -l links them, --no-console makes a windowed program ==="
WORK="$(mktemp -d)"
printf 'extern fn cbrt(x: f64) -> f64;\nfn main() { unsafe { print(cbrt(27.0) > 2.9); } }\n' > "$WORK/lib.oc"
for flag in "-l m" "-lm" "--no-console -l m -O2"; do
  TOTAL=$((TOTAL + 1))
  got="$("$OCC" run "$WORK/lib.oc" $flag 2>&1 || true)"
  if [ "$got" = "true" ]; then
    echo "  [PASS] occ run $flag"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] occ run $flag printed: $got"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== Standard input: stdin_line, stdin_i64, stdin_char, stdin_all (and the deprecated read_*) ==="
WORK="$(mktemp -d)"
{ printf '  Ada \r\n-42\n7x\n-2147483649\nabc\r\n\n'; head -c 100000 /dev/zero | tr '\0' x; printf '\ntail1\ntail2'; } > "$WORK/input"
head -c 2000 /dev/zero | tr '\0' y > "$WORK/long"
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/stdin/read_input.oc" -o "$WORK/read_input" --backend "$backend" >/dev/null
  if [ "$("$WORK/read_input" < "$WORK/input")" = "$(cat "$ROOT/tests/stdin/read_input.expected")" ]; then
    echo "  [PASS] read_input.oc (--backend $backend): lines, \\r\\n, numbers, a 100000-byte line, EOF"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] read_input.oc (--backend $backend) printed:"
    "$WORK/read_input" < "$WORK/input" | head -20
    exit 1
  fi
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/stdin/stdin_union.oc" -o "$WORK/stdin_union" --backend "$backend" >/dev/null
  if [ "$("$WORK/stdin_union" < "$WORK/input")" = "$(cat "$ROOT/tests/stdin/stdin_union.expected")" ]; then
    echo "  [PASS] stdin_union.oc (--backend $backend): stdin_line, stdin_i64, stdin_all and each StdinError"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] stdin_union.oc (--backend $backend) printed:"
    "$WORK/stdin_union" < "$WORK/input" | head -20
    exit 1
  fi
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/stdin/stdin_char.oc" -o "$WORK/stdin_char" --backend "$backend" >/dev/null
  if [ "$(printf 'h\n  yes please\n\n \t \r\n\x27x\n\303\251\n\000a\n42\nz' | "$WORK/stdin_char")" = "$(cat "$ROOT/tests/stdin/stdin_char.expected")" ]; then
    echo "  [PASS] stdin_char.oc (--backend $backend): the first character of a line, empty lines, EOF"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] stdin_char.oc (--backend $backend)"
    exit 1
  fi
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/stdin/longest_line.oc" -o "$WORK/longest_line" --backend "$backend" >/dev/null
  if [ "$(printf 'x\nlonger\nmid\n' | "$WORK/longest_line")" = "$(cat "$ROOT/tests/stdin/longest_line.expected")" ]; then
    echo "  [PASS] longest_line.oc (--backend $backend): lengths and lines kept across loop iterations"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] longest_line.oc (--backend $backend)"
    exit 1
  fi
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/stdin/read_line_oom.oc" -o "$WORK/read_line_oom" --backend "$backend" >/dev/null
  set +e
  out="$("$WORK/read_line_oom" < "$WORK/long" 2>&1)"
  RC=$?
  set -e
  if [ "$RC" -ne 0 ] && [ "$out" = "panic: arena out of memory" ]; then
    echo "  [PASS] read_line_oom.oc (--backend $backend): a line too long for the arena panics"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] read_line_oom.oc (--backend $backend): exit $RC, printed '$out'"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== Fuzzer regressions (tests/fuzz_regressions): each finding stays fixed ==="
# "// expect: reject <text>": rejected with <text>, on both backends.
# "// expect: run": accepted, and with --arena-poison exits 0 and prints the same on both.
# "// expect: panic <text>": accepted, and stops with <text> and a non-zero exit on both.
for t in "$ROOT"/tests/fuzz_regressions/*.oc; do
  base="$(basename "$t")"
  expect="$(sed -n '1s|^// expect: ||p' "$t")"
  TOTAL=$((TOTAL + 1))
  if [ "${expect%% *}" = "reject" ]; then
    want="${expect#reject }"
    for backend in c native; do
      if out="$("$OCC" build "$t" -o /tmp/oc_fz_bin --backend "$backend" 2>&1)"; then
        echo "  [FAIL] $base (--backend $backend): accepted, expected: $want"
        exit 1
      elif ! grep -qF -- "$want" <<<"$out"; then
        echo "  [FAIL] $base (--backend $backend): rejected with '$out', expected: $want"
        exit 1
      fi
    done
    echo "  [PASS] $base rejected: $want"
  elif [ "$expect" = "run" ]; then
    got_c=""
    for backend in c native; do
      if ! out="$("$OCC" build "$t" -o /tmp/oc_fz_bin --backend "$backend" --arena-poison 2>&1)"; then
        echo "  [FAIL] $base (--backend $backend) was rejected: $out"
        exit 1
      fi
      set +e
      got="$(/tmp/oc_fz_bin 2>&1)"
      RC=$?
      set -e
      if [ "$RC" -ne 0 ]; then
        echo "  [FAIL] $base (--backend $backend, --arena-poison) exited $RC: $got"
        exit 1
      fi
      if [ "$backend" = c ]; then
        got_c="$got"
      elif [ "$got" != "$got_c" ]; then
        echo "  [FAIL] $base: C printed '$got_c', native printed '$got'"
        exit 1
      fi
    done
    echo "  [PASS] $base runs cleanly under --arena-poison on both backends"
  elif [ "${expect%% *}" = "panic" ]; then
    want="${expect#panic }"
    for backend in c native; do
      if ! out="$("$OCC" build "$t" -o /tmp/oc_fz_bin --backend "$backend" --arena-poison 2>&1)"; then
        echo "  [FAIL] $base (--backend $backend) was rejected: $out"
        exit 1
      fi
      set +e
      got="$(/tmp/oc_fz_bin 2>&1)"
      RC=$?
      set -e
      if [ "$RC" -eq 0 ] || ! grep -qF -- "$want" <<<"$got"; then
        echo "  [FAIL] $base (--backend $backend): exit $RC, printed '$got', expected: $want"
        exit 1
      fi
    done
    echo "  [PASS] $base panics on both backends: $want"
  else
    echo "  [FAIL] $base: first line must be '// expect: reject <text>', '// expect: run' or '// expect: panic <text>'"
    exit 1
  fi
  rm -f /tmp/oc_fz_bin
  PASS=$((PASS + 1))
done

echo "=== [4/4] Cross-Target PE32+ Verification (--backend native --target windows-x86_64) ==="
PE_OUT=/tmp/oc_pe_bin
pe_check() {
  python3 "$ROOT/tests/check_pe.py" "$PE_OUT.exe" >/dev/null
}
# Trap probes use no OS intrinsics, so each must emit a valid W^X PE32+ image.
for p in "${RUNTIME_TRAP[@]}"; do
  TOTAL=$((TOTAL + 1))
  rm -f "$PE_OUT.exe"
  if "$OCC" build "$ROOT/tests/probes/$p" -o "$PE_OUT" --backend native --target windows-x86_64 >/dev/null 2>&1 && pe_check; then
    echo "  [PASS] $p -> valid PE32+ (AMD64, W^X .text/.rdata, KERNEL32 imports)"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $p did not produce a valid PE32+ image"
    exit 1
  fi
done
# Every example must emit a valid PE32+: arenas and file I/O run on KERNEL32 (std/sys/windows.oc).
for ex in "$ROOT"/examples/*.oc; do
  base="$(basename "$ex")"
  if [ "$base" = "math_utils.oc" ] || [ "$base" = "bad_stack_escape.oc" ]; then
    continue
  fi
  TOTAL=$((TOTAL + 1))
  rm -f "$PE_OUT.exe"
  if out="$("$OCC" build "$ex" -o "$PE_OUT" --backend native --target windows-x86_64 2>&1)" && pe_check; then
    echo "  [PASS] $base -> valid PE32+"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $base did not produce a valid PE32+ image:"
    echo "$out"
    exit 1
  fi
done
rm -f "$PE_OUT.exe"

echo "=== Documentation examples (docs/*.html, README.md) ==="
python3 "$ROOT/tests/check_docs.py" "$OCC"

echo "=== ALL $PASS / $TOTAL PROBE & EXAMPLE CHECKS PASSED ==="
