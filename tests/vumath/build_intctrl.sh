#!/bin/bash
# Build and run tests/vumath/test_vu_intctrl.cpp as 32-bit and 64-bit, -O0 and -O2, and compare digests.
# Run from anywhere:  bash tests/vumath/build_intctrl.sh      (from D:\GT4)
# Uses only D:/GT4/tools/llvm/bin/clang.exe; SSE math, no fast-math. Output goes to build/vumath_intctrl_tmp.
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
CLANG="$ROOT/tools/llvm/bin/clang.exe"
GLM="$ROOT/ref_src/glm"
OUT="$ROOT/build/vumath_intctrl_tmp"
mkdir -p "$OUT"
SRC="$ROOT/tests/vumath/test_vu_intctrl.cpp"
fail=0
digests=""
for arch in i686 x86_64; do
  if [ "$arch" = i686 ]; then ARCHFLAGS="-msse2 -mfpmath=sse"; else ARCHFLAGS="-mfpmath=sse"; fi
  for opt in O0 O2; do
    exe="$OUT/test_intctrl_${arch}_${opt}.exe"
    rm -f "$exe"
    echo "== build $arch -$opt"
    "$CLANG" --target=${arch}-pc-windows-msvc -std=c++17 -$opt $ARCHFLAGS -ffp-contract=off -fno-fast-math \
        -Wall -Wextra -I "$GLM" "$SRC" -o "$exe" || { echo "BUILD FAILED $arch $opt"; fail=1; continue; }
    echo "== run   $arch -$opt"
    outp="$("$exe")"; rc=$?
    echo "$outp" | tail -n 4
    [ $rc -ne 0 ] && { echo "RUN FAILED rc=$rc ($arch $opt)"; fail=1; }
    digests="$digests$(echo "$outp" | grep '^digest')\n"
  done
done
n=$(printf "$digests" | sort -u | grep -c digest)
if [ "$n" -eq 1 ]; then echo "digests identical across all 4 configurations"; else echo "DIGEST MISMATCH"; printf "$digests"; fail=1; fi
[ $fail -eq 0 ] && echo "ALL PASS" || echo "FAILURES"
exit $fail
