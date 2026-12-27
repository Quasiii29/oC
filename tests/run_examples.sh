#!/usr/bin/env bash
# Every program in examples/ builds and runs to exit 0, on each backend given. run_probes.sh
# runs it on Linux (both backends); CI runs it on macOS (C backend).
#
#   tests/run_examples.sh [path/to/occ] [backend...]   (backends: c native; default both)
#
# math_utils.oc is a module (no main), bad_stack_escape.oc must be rejected (showcase.sh),
# cli_cat.oc is given a file to print (without one it prints its usage and exits 1), and
# raster_demo.oc writes its picture to a scratch file, which must be the README's image
# (docs/images/raster_demo.png) byte for byte, on every backend and platform, and
# guess.oc gets four answers, one of them empty.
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

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
printf 'higher\n\n l\ny\n' > "$WORK/answers"
pass=0
failed=0
for ex in "$ROOT"/examples/*.oc; do
  base="$(basename "$ex")"
  case "$base" in math_utils.oc | bad_stack_escape.oc) continue ;; esac
  args=()
  input=/dev/null
  [ "$base" = "guess.oc" ] && input="$WORK/answers"
  [ "$base" = "cli_cat.oc" ] && args=("$ROOT/README.md")
  [ "$base" = "raster_demo.oc" ] && args=("$WORK/raster_demo.png")
  for backend in "${BACKENDS[@]}"; do
    if ! "$OCC" build "$ex" -o "$WORK/ex" --backend "$backend" >"$WORK/build.log" 2>&1; then
      echo "  [FAIL] $base (--backend $backend) does not build:"
      cat "$WORK/build.log"
      failed=$((failed + 1))
      continue
    fi
    set +e
    # ${args[@]+...}: bash 3.2 (macOS) calls an empty array unbound under set -u.
    (cd "$ROOT" && "$WORK/ex$EXE" ${args[@]+"${args[@]}"}) <"$input" >"$WORK/run.log" 2>&1
    rc=$?
    set -e
    if [ "$rc" -ne 0 ]; then
      echo "  [FAIL] $base (--backend $backend) exited $rc:"
      tail -n 20 "$WORK/run.log"
      failed=$((failed + 1))
      continue
    fi
    if [ "$base" = "raster_demo.oc" ] && ! cmp -s "$WORK/raster_demo.png" "$ROOT/docs/images/raster_demo.png"; then
      echo "  [FAIL] $base (--backend $backend) drew a picture other than docs/images/raster_demo.png"
      failed=$((failed + 1))
      continue
    fi
    if [ "$base" = "guess.oc" ] && [ "$(tail -n 1 "$WORK/run.log" | tr -d '\r')" != "Is it 500? Is it 750? Is it 750? Is it 625? Got it! Number of guesses: 4" ]; then
      echo "  [FAIL] $base (--backend $backend) printed:"
      cat "$WORK/run.log"
      failed=$((failed + 1))
      continue
    fi
    echo "  [PASS] $base (--backend $backend) builds and runs"
    pass=$((pass + 1))
  done
done
echo "examples: $pass passed, $failed failed"
[ "$failed" -eq 0 ]
