#!/usr/bin/env bash
# Build and run tests/hw/test_vu1_packed.cpp as the port builds it (SSE2 math; 32 bit, and 64 bit), at -O0 and -O2.
# Nothing is written into the repo: executables go to $OUT (default $TEMP/gt4_vu1_packed).
set -u
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
. "$ROOT/tests/cross.sh"
OUT="${OUT:-${TEMP:-/tmp}/gt4_vu1_packed}"
mkdir -p "$OUT"
rc=0
for arch in $ARCHES; do for opt in O0 O2; do
  exe="$OUT/test_vu1_packed_${arch}_$opt.exe"
  echo "== build $arch -$opt"
  if ! cross $arch -std=c++17 -fno-fast-math -ffp-contract=off -msse4.1 -mfpmath=sse \
       -"$opt" -I"$ROOT/src" -D_CRT_SECURE_NO_WARNINGS "$ROOT/tests/hw/test_vu1_packed.cpp" -o "$exe"; then
    echo "BUILD FAILED: $arch -$opt"; rc=1; continue
  fi
  run "$exe" || rc=1
done; done
[ $rc -eq 0 ] && echo "RESULT: PASS" || echo "RESULT: FAIL"
exit $rc
