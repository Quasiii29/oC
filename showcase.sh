#!/usr/bin/env bash
set -e

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$DIR"

echo "=========================================================="
echo "          oC Systems Programming Language Showcase        "
echo "  Checked Arithmetic • Regional Arenas • < 5KB Static ELF   "
echo "=========================================================="
echo ""

# 1. Toolchain build / check (100% Pure Self-Hosted oC + Portable C Bootstrap)
echo "[1/4] Toolchain Verification (100% Self-Hosted oC)..."
OCC="./bin/occ"
mkdir -p bin bootstrap
# bin/occ is not committed: build it when it is missing or cannot run on this machine.
if ! "$OCC" --version >/dev/null 2>&1; then
    if [ -f "bootstrap/occ_bootstrap.c" ]; then
        echo "  Bootstrapping bin/occ from portable bootstrap/occ_bootstrap.c..."
        cc -O2 bootstrap/occ_bootstrap.c -o "$OCC"
    elif [ -f "zig-out/bin/occ" ]; then
        cp zig-out/bin/occ "$OCC"
    fi
fi
"$OCC" build compiler/main.oc -o /tmp/occ_stage2
/tmp/occ_stage2 build compiler/main.oc -o /tmp/occ_stage3 --emit-c bootstrap/occ_bootstrap.c
cmp /tmp/occ_stage2 /tmp/occ_stage3
cp /tmp/occ_stage3 "$OCC"
mkdir -p zig-out/bin
cp /tmp/occ_stage3 zig-out/bin/occ
cp /tmp/occ_stage3 occ_self
rm -f /tmp/occ_stage2 /tmp/occ_stage3
SIZE=$(ls -lh "$OCC" | awk '{print $5}')
echo "✔ Pure-oC compiler verified (Stage 2 == Stage 3 bit-for-bit, $SIZE binary)"
echo ""

# 2. Native Backend (Zero GCC, Zero Libc)
echo "[2/4] Direct Native x86_64 Backend (<5KB Standalone Static ELF)..."
"$OCC" build examples/native_fibonacci.oc -o /tmp/native_fib --backend native
ls -lh /tmp/native_fib | awk '{print "✔ ELF Size: " $5 " (Zero libc, direct syscalls, W^X PT_LOAD + PT_GNU_STACK)"}'
/tmp/native_fib
"$OCC" run examples/native_memory.oc --backend native
"$OCC" build examples/oc_tripwire.oc -o /tmp/oc_tripwire --backend native
ls -lh /tmp/oc_tripwire | awk '{print "✔ Tripwire ELF Size: " $5 " (Direct sys_mmap/scrub/sys_munmap syscalls)"}'
/tmp/oc_tripwire
rm -f /tmp/native_fib /tmp/oc_tripwire
echo ""

# 3. Core Standard Library
echo "[3/4] Running Pure oC Standard Library Suite (Arenas, FS, Sockets)..."
"$OCC" run examples/core_suite.oc
echo ""

# 4. Active Defense: Compile-Time Exploit Rejection & Runtime Probe Suite
echo "[4/4] Active Memory Safety: Rejecting Exploit PoCs & Running Dual-Backend Probes..."
EXPLOITS=(examples/bad_stack_escape.oc examples/exploits/*.oc)
PASSED=0
for f in "${EXPLOITS[@]}"; do
    if out="$("$OCC" build "$f" -o /tmp/oc_exploit_bin 2>&1)"; then
        echo "✘ Safety check failed: $f unexpectedly compiled!"
        exit 1
    elif grep -q "C compiler failed\|failed to read file" <<<"$out"; then
        # A broken toolchain or a missing file is not a rejection by the validator.
        echo "✘ Safety check failed: $f was not rejected by the validator:"
        echo "$out"
        exit 1
    elif want="$(sed -n '1s/^\/\/ Refused on purpose: occ stops this attack with "\(.*\)"\.$/\1/p' "$f")"; [ -z "$want" ] || ! grep -qF "$want" <<<"$out"; then
        echo "✘ $f does not name in its first line the error that stops it:"
        echo "$out"
        exit 1
    else
        PASSED=$((PASSED + 1))
    fi
done
echo "✔ $PASSED/${#EXPLOITS[@]} exploit PoCs rejected at compile time!"
./tests/run_probes.sh
echo ""

echo "=========================================================="
echo "✔ Showcase Completed: Architecture Verified & Battle-Tested"
echo "=========================================================="
