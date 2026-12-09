#!/usr/bin/env bash
# Backend parity: every tests/parity/*.oc must print the same on the C and native backends,
# and match <name>.expected (independently computed results, last line "exit N") where there
# is one. run_probes.sh runs it on Linux; CI runs it on Windows (MSYS2 bash) as well.
#
#   tests/run_parity.sh [path/to/occ] [backend...]   (backends: c native; default both)
#
# With one backend (macOS has only the C one) each test is checked against its .expected file,
# which every test has.
#
# Prints one [PASS] / [SKIP] / [FAIL] line per test, and exits 1 if any test failed.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OCC="${1:-$ROOT/bin/occ}"
shift || true
BACKENDS=("$@")
[ "${#BACKENDS[@]}" -gt 0 ] || BACKENDS=(c native)
FIRST="${BACKENDS[0]}"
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
for t in "$ROOT"/tests/parity/*.oc; do
  base="$(basename "$t")"
  reason="$(skip_reason "${base%.oc}")"
  if [ -n "$reason" ]; then
    echo "  [SKIP] $base on $PLATFORM: $reason"
    skipped=$((skipped + 1))
    continue
  fi
  built=1
  for backend in "${BACKENDS[@]}"; do
    if ! "$OCC" build "$t" -o "$WORK/p_$backend" --backend "$backend" >"$WORK/build.log" 2>&1; then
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
    if ! cmp -s "$WORK/$FIRST.out" "$WORK/want"; then
      echo "  [FAIL] $base: output differs from $(basename "$want"):"
      diff "$WORK/$FIRST.out" "$WORK/want" || true
      failed=$((failed + 1))
      continue
    fi
  elif [ "${#BACKENDS[@]}" -lt 2 ]; then
    echo "  [FAIL] $base has no $(basename "$want"): with one backend there is nothing to compare"
    failed=$((failed + 1))
    continue
  fi
  if [ "${#BACKENDS[@]}" -ge 2 ] && ! cmp -s "$WORK/c.out" "$WORK/native.out"; then
    echo "  [FAIL] $base: C and native output differ:"
    diff "$WORK/c.out" "$WORK/native.out" || true
    failed=$((failed + 1))
    continue
  fi
  echo "  [PASS] $base (${BACKENDS[*]}: identical output$([ -f "$want" ] && echo ", matches $(basename "$want")"))"
  pass=$((pass + 1))
done
echo "parity: $pass passed, $skipped skipped, $failed failed on $PLATFORM"
[ "$failed" -eq 0 ]
