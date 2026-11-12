#!/bin/bash
# Build and run tests/vumath/test_vu_float.cpp as 32-bit and 64-bit, -O0 and -O2 (SSE math, no
# fast-math), then confirm every build produced the same results (FNV hash of all observed values).
# Run from anywhere: bash tests/vumath/build_float.sh
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
CLANG="$ROOT/tools/llvm/bin/clang.exe"
GLM="$ROOT/ref_src/glm"
OUT="${TMPDIR:-/tmp}/vumath_float_build"
mkdir -p "$OUT"
rc=0
hashes=""
for arch in i686 x86_64; do
  for opt in O0 O2; do
    exe="$OUT/test_vu_float_${arch}_${opt}.exe"
    extra=""
    [ "$arch" = i686 ] && extra="-msse2 -mfpmath=sse"
    "$CLANG" --target=${arch}-pc-windows-msvc -std=c++17 -$opt $extra -ffp-contract=off -fno-fast-math \
      -Wall -Wextra -I"$GLM" -o "$exe" "$ROOT/tests/vumath/test_vu_float.cpp" 2>"$OUT/build_${arch}_${opt}.log"
    if [ $? -ne 0 ]; then echo "BUILD FAIL $arch -$opt"; tail -20 "$OUT/build_${arch}_${opt}.log"; rc=1; continue; fi
    "$exe" > "$OUT/run_${arch}_${opt}.log"; r=$?
    line=$(grep '^SUMMARY' "$OUT/run_${arch}_${opt}.log")
    echo "$arch -$opt exit=$r  $line"
    [ $r -ne 0 ] && { grep '^FAIL' "$OUT/run_${arch}_${opt}.log" | head; rc=1; }
    hashes="$hashes $(echo "$line" | sed 's/.*hash=//')"
  done
done
uniq=$(echo $hashes | tr ' ' '\n' | sort -u | wc -l)
if [ "$uniq" = 1 ] && [ -n "$hashes" ]; then echo "IDENTICAL results across all builds (hash $(echo $hashes | cut -d' ' -f1))"; else echo "MISMATCH across builds: $hashes"; rc=1; fi
[ $rc = 0 ] && echo "ALL PASS" || echo "FAILED"
exit $rc
