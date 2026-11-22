#!/usr/bin/env bash
# Build and run tests/hw/test_vu1_packed.cpp as the port builds it (32-bit, SSE2 math), at -O0 and -O2.
# Nothing is written into the repo: executables go to $OUT (default $TEMP/gt4_vu1_packed).
set -u
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CLANG="$ROOT/tools/llvm/bin/clang.exe"
OUT="${OUT:-${TEMP:-/tmp}/gt4_vu1_packed}"
mkdir -p "$OUT"
rc=0
for opt in O0 O2; do
  exe="$OUT/test_vu1_packed_$opt.exe"
  echo "== build i686 -$opt"
  if ! "$CLANG" -std=c++17 -fno-fast-math -ffp-contract=off -msse2 -mfpmath=sse --target=i686-pc-windows-msvc \
       -"$opt" -I"$ROOT/src" -D_CRT_SECURE_NO_WARNINGS "$ROOT/tests/hw/test_vu1_packed.cpp" -o "$exe"; then
    echo "BUILD FAILED: -$opt"; rc=1; continue
  fi
  "$exe" || rc=1
done
[ $rc -eq 0 ] && echo "RESULT: PASS" || echo "RESULT: FAIL"
exit $rc
