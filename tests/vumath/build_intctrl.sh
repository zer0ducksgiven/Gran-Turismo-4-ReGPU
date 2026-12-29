#!/bin/bash
# Build and run tests/vumath/test_vu_intctrl.cpp as 32-bit and 64-bit, -O0 and -O2, and compare digests.
# (on Linux 64-bit only). Run from anywhere:  bash tests/vumath/build_intctrl.sh
# Uses only tools/llvm's clang; SSE math, no fast-math. Output goes to build/vumath_intctrl_tmp.
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
. "$ROOT/tests/cross.sh"
GLM="$ROOT/ref_src/glm"
OUT="$ROOT/build/vumath_intctrl_tmp"
mkdir -p "$OUT"
SRC="$ROOT/tests/vumath/test_vu_intctrl.cpp"
fail=0
digests=""
for arch in $ARCHES; do
  if [ "$arch" = i686 ]; then ARCHFLAGS="-msse2 -mfpmath=sse"; else ARCHFLAGS="-mfpmath=sse"; fi
  for opt in O0 O2; do
    exe="$OUT/test_intctrl_${arch}_${opt}.exe"
    rm -f "$exe"
    echo "== build $arch -$opt"
    cross $arch -std=c++17 -msse4.1 -$opt $ARCHFLAGS -ffp-contract=off -fno-fast-math \
        -Wall -Wextra -I "$GLM" "$SRC" -o "$exe" || { echo "BUILD FAILED $arch $opt"; fail=1; continue; }
    echo "== run   $arch -$opt"
    outp="$(run "$exe")"; rc=$?
    echo "$outp" | tail -n 4
    [ $rc -ne 0 ] && { echo "RUN FAILED rc=$rc ($arch $opt)"; fail=1; }
    digests="$digests$(echo "$outp" | grep '^digest')\n"
  done
done
n=$(printf "$digests" | sort -u | grep -c digest)
if [ "$n" -eq 1 ]; then echo "digests identical across all configurations ($ARCHES, -O0 and -O2)"; else echo "DIGEST MISMATCH"; printf "$digests"; fail=1; fi
[ $fail -eq 0 ] && echo "ALL PASS" || echo "FAILURES"
exit $fail
