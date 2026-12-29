#!/usr/bin/env bash
# Build and run tests/vumath/test_vu_divconv.cpp as 32-bit and 64-bit, at -O0 and -O2, with SSE math
# and no fast-math, then confirm that all the runs print the identical result hash.
# NOTE: the hash only proves build-to-build identity, not correctness (the per-row checks do that).
# Run from anywhere:  bash tests/vumath/build_divconv.sh   (Git Bash on Windows; on Linux 64-bit only)
# Nothing is written into the repo: objects and executables go to $OUT (default $TEMP/gt4_divconv).
set -u
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
. "$ROOT/tests/cross.sh"
GLM="$ROOT/ref_src/glm"
OUT="${OUT:-${TEMP:-/tmp}/gt4_divconv}"
SRC="$ROOT/tests/vumath/test_vu_divconv.cpp"
mkdir -p "$OUT"

COMMON=(-std=c++17 -msse4.1 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -fno-finite-math-only
        -I"$GLM" -DGLM_FORCE_PURE -DGLM_ENABLE_EXPERIMENTAL=0 -D_CRT_SECURE_NO_WARNINGS)

rc=0
want=0
hashes=()
for arch in $ARCHES; do
  for opt in O0 O2; do
    want=$((want+1))
    exe="$OUT/test_divconv_${arch}_${opt}.exe"
    flags=("${COMMON[@]}" "-$opt")
    [ "$arch" = i686 ] && flags+=(-msse2 -mfpmath=sse)
    echo "== build $arch -$opt"
    if ! cross $arch "${flags[@]}" "$SRC" -o "$exe"; then
      echo "BUILD FAILED: $arch -$opt"; rc=1; continue
    fi
    log="$OUT/run_${arch}_${opt}.txt"
    run "$exe" > "$log"; code=$?
    tail -2 "$log" | sed "s/^/   [$arch -$opt] /"
    [ $code -ne 0 ] && { echo "TEST FAILURES: $arch -$opt (see $log)"; grep '^FAIL' "$log" | head -20; rc=1; }
    hashes+=("$(grep '^HASH' "$log" | cut -d' ' -f2)")
  done
done

uniq_n=$(printf '%s\n' "${hashes[@]}" | sort -u | wc -l)
if [ "${#hashes[@]}" -ne $want ] || [ "$uniq_n" -ne 1 ] || [ -z "${hashes[0]}" ]; then
  echo "HASH MISMATCH across builds: ${hashes[*]}"; rc=1
else
  echo "all $want builds ($ARCHES x O0/O2) identical, hash ${hashes[0]}"
fi
[ $rc -eq 0 ] && echo "RESULT: PASS" || echo "RESULT: FAIL"
exit $rc
