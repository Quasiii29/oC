#!/usr/bin/env bash
# Backend parity: every tests/parity/*.oc must print the same on the C and native backends,
# and match <name>.expected (independently computed results, last line "exit N") where there
# is one. run_probes.sh runs it on Linux; CI runs it on Windows (MSYS2 bash) as well.
#
#   tests/run_parity.sh [path/to/occ] [backend...]   (backends: c c-O2 native; default: c native)
#
# With one backend (macOS has only the C one) each test is checked against its .expected file,
# which every test has. tests/parity_c holds what only the C backend can build: calls of C functions.
#
# c-O2 is the C backend with -O2: the C compiler must not change what a program does (#275).
#
# Prints one [PASS] / [SKIP] / [FAIL] line per test, and exits 1 if any test failed.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OCC="${1:-$ROOT/bin/occ}"
shift || true
BACKENDS=("$@")
[ "${#BACKENDS[@]}" -gt 0 ] || BACKENDS=(c native)
EXE=""
PLATFORM=posix
case "$(uname -s)" in
  MINGW* | MSYS* | CYGWIN*) EXE=".exe"; PLATFORM=windows ;;
esac

# Tests that cannot mean the same thing on this platform, each with its reason. Anything not
# listed here runs: a skip is a decision, not an omission.
skip_reason() {
  case "$PLATFORM:$1" in
    windows:system_signal) echo "a command ended by a POSIX signal: Windows has no signals" ;;
    *) ;;
  esac
}

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
pass=0
skipped=0
failed=0
for t in "$ROOT"/tests/parity/*.oc "$ROOT"/tests/parity_c/*.oc; do
  base="$(basename "$t")"
  backends=("${BACKENDS[@]}")
  if [[ "$t" == */parity_c/* ]]; then
    backends=()
    for backend in "${BACKENDS[@]}"; do [ "$backend" = native ] || backends+=("$backend"); done
    [ "${#backends[@]}" -gt 0 ] || continue
  fi
  first="${backends[0]}"
  reason="$(skip_reason "${base%.oc}")"
  if [ -n "$reason" ]; then
    echo "  [SKIP] $base on $PLATFORM: $reason"
    skipped=$((skipped + 1))
    continue
  fi
  built=1
  for backend in "${backends[@]}"; do
    flags=(--backend "$backend")
    [ "$backend" != c-O2 ] || flags=(--backend c -O2)
    if ! "$OCC" build "$t" -o "$WORK/p_$backend" "${flags[@]}" >"$WORK/build.log" 2>&1; then
      echo "  [FAIL] $base does not build with --backend $backend:"
      cat "$WORK/build.log"
      built=0
      break
    fi
    set +e
    "$WORK/p_$backend$EXE" </dev/null >"$WORK/$backend.raw" 2>&1
    echo "exit $?" >>"$WORK/$backend.raw"
    set -e
    # The C backend's stdout is in text mode on Windows (\n is written as \r\n).
    tr -d '\r' <"$WORK/$backend.raw" >"$WORK/$backend.out"
  done
  if [ "$built" -eq 0 ]; then
    failed=$((failed + 1))
    continue
  fi
  want="${t%.oc}.expected"
  if [ -f "$want" ]; then
    tr -d '\r' <"$want" >"$WORK/want"
    if ! cmp -s "$WORK/$first.out" "$WORK/want"; then
      echo "  [FAIL] $base: output differs from $(basename "$want"):"
      diff "$WORK/$first.out" "$WORK/want" || true
      failed=$((failed + 1))
      continue
    fi
  elif [ "${#backends[@]}" -lt 2 ]; then
    echo "  [FAIL] $base has no $(basename "$want"): with one backend there is nothing to compare"
    failed=$((failed + 1))
    continue
  fi
  for backend in "${backends[@]}"; do
    if ! cmp -s "$WORK/$first.out" "$WORK/$backend.out"; then
      echo "  [FAIL] $base: $first and $backend output differ:"
      diff "$WORK/$first.out" "$WORK/$backend.out" || true
      failed=$((failed + 1))
      continue 2
    fi
  done
  echo "  [PASS] $base (${backends[*]}: identical output$([ -f "$want" ] && echo ", matches $(basename "$want")"))"
  pass=$((pass + 1))
done
echo "parity: $pass passed, $skipped skipped, $failed failed on $PLATFORM"
[ "$failed" -eq 0 ]
