#!/usr/bin/env bash
# The probe lists of tests/probe_lists.sh, on both backends: every COMPILE_REJECT probe must
# fail to compile with its message, and every RUNTIME_TRAP probe must compile, then stop with
# "panic: ..." and a non-zero exit (not crash). run_probes.sh runs it on Linux; CI runs it on
# Windows (MSYS2 bash) and macOS as well.
#
#   tests/run_probe_lists.sh [path/to/occ] [backend...]   (backends: c native; default both)
#
# Prints one [PASS] / [FAIL] line per probe and backend, and exits 1 if any failed.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OCC="${1:-$ROOT/bin/occ}"
shift || true
BACKENDS=("$@")
[ "${#BACKENDS[@]}" -gt 0 ] || BACKENDS=(c native)
EXE=""
case "$(uname -s)" in
  MINGW* | MSYS* | CYGWIN*) EXE=".exe" ;;
esac
source "$ROOT/tests/probe_lists.sh"

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
pass=0
failed=0

echo "=== Compile-time rejection probes (${BACKENDS[*]}) ==="
for entry in "${COMPILE_REJECT[@]}"; do
  p="${entry%%|*}"
  want="${entry#*|}"
  for backend in "${BACKENDS[@]}"; do
    if out="$("$OCC" build "$ROOT/tests/probes/$p" -o "$WORK/probe" --backend "$backend" 2>&1)"; then
      echo "  [FAIL] $p (--backend $backend) unexpectedly compiled!"
      failed=$((failed + 1))
    elif grep -q "^panic: " <<<"$out"; then
      echo "  [FAIL] $p (--backend $backend): the compiler panicked: $out"
      failed=$((failed + 1))
    elif grep -qF -- "$want" <<<"$out"; then
      echo "  [PASS] $p (--backend $backend) rejected: $want"
      pass=$((pass + 1))
    else
      echo "  [FAIL] $p (--backend $backend) failed, but not with the expected error \"$want\":"
      echo "$out"
      failed=$((failed + 1))
    fi
  done
done

echo "=== Runtime trap probes (${BACKENDS[*]}) ==="
for p in "${RUNTIME_TRAP[@]}"; do
  for backend in "${BACKENDS[@]}"; do
    if ! "$OCC" build "$ROOT/tests/probes/$p" -o "$WORK/probe" --backend "$backend" >"$WORK/build.log" 2>&1; then
      echo "  [FAIL] $p (--backend $backend) did not compile:"
      cat "$WORK/build.log"
      failed=$((failed + 1))
      continue
    fi
    set +e
    out="$("$WORK/probe$EXE" 2>&1 </dev/null)"
    rc=$?
    set -e
    out="$(tr -d '\r' <<<"$out")"
    # A controlled trap prints "panic: ..." and exits non-zero; a crash (e.g. SIGSEGV) is not a pass.
    if [ "$rc" -ne 0 ] && grep -q "^panic: " <<<"$out"; then
      echo "  [PASS] $p (--backend $backend) trapped at runtime (exit $rc, $(grep "^panic: " <<<"$out" | head -n 1))"
      pass=$((pass + 1))
    else
      echo "  [FAIL] $p (--backend $backend) did not trap (exit $rc):"
      echo "$out"
      failed=$((failed + 1))
    fi
  done
done

echo "probes: $pass passed, $failed failed"
[ "$failed" -eq 0 ]
