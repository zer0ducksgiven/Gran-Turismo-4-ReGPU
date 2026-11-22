#!/bin/bash
# One-shot guard: runs every foundation test and checker, prints one result line each, exits
# non-zero if any failed. Usage: bash tools/check_all.sh
# The report-only checkers (float params, passthrough, short float calls) run read-only (no --fix);
# they fail the guard only if they crash. Their finding counts are printed so a later task can
# compare them with the baseline.
# tests/hw/test_guest_types.cpp is built and run (32 and 64 bit) by check_64bit.py --selftest.
cd "$(dirname "$0")/.." || exit 2
CLANG="$PWD/tools/llvm/bin/clang.exe"
OUT="${TMPDIR:-/tmp}/check_all"
mkdir -p "$OUT"
fails=0
PY="py -3"

# step NAME CMD...   output goes to $OUT/NAME.log; prints PASS/FAIL line
step() {
  local name="$1"; shift
  "$@" >"$OUT/$name.log" 2>&1
  local rc=$?
  if [ $rc -eq 0 ]; then echo "PASS  $name"
  else echo "FAIL  $name (exit $rc, log $OUT/$name.log)"; tail -5 "$OUT/$name.log" | sed 's/^/        /'; fails=$((fails+1)); fi
}
note() { tail -n "${2:-1}" "$OUT/$1.log" | sed 's/^/        /'; }

for t in build_float build_divconv build_intctrl; do
  step "vumath_$t" bash "tests/vumath/$t.sh"
  grep -h "IDENTICAL\|ALL PASS\|MISMATCH" "$OUT/vumath_$t.log" | sed 's/^/        /'
done

# the translator's packed VU code against the scalar form it replaced (bit-identical)
step vu1_packed bash tests/hw/build_vu1_packed.sh
note vu1_packed

step struct_offsets_selftest $PY tools/check_struct_offsets.py --selftest
note struct_offsets_selftest

# --all-overrides exits 0 even with mismatches; the plan expects exactly 6 known WIDTH-C until task 6.2
$PY tools/check_struct_offsets.py --all-overrides >"$OUT/struct_offsets_all.log" 2>&1; rc=$?
mm=$(grep '^mismatches:' "$OUT/struct_offsets_all.log")
if [ $rc -eq 0 ] && [ "$mm" = "mismatches: WIDTH-C=6  (total 6 in 3 functions)" ]; then
  echo "PASS  struct_offsets_all_overrides"; echo "        $mm"
else
  echo "FAIL  struct_offsets_all_overrides (exit $rc; expected 'mismatches: WIDTH-C=6  (total 6 in 3 functions)')"
  echo "        got: ${mm:-<no mismatches line>}"; fails=$((fails+1))
fi

step hw_addresses $PY tools/check_hw_addresses.py
grep -h '^RESULT' "$OUT/hw_addresses.log" | sed 's/^/        /'

step 64bit_selftest $PY tools/check_64bit.py --selftest
note 64bit_selftest

for arch in i686 x86_64; do
  exe="$OUT/test_ps2_hw_$arch.exe"
  if "$CLANG" --target=$arch-pc-windows-msvc -x c++ -std=c++17 -DPS2_HW_SELFTEST tests/hw/test_ps2_hw.cpp -o "$exe" >"$OUT/build_test_ps2_hw_$arch.log" 2>&1; then
    step "hw_test_ps2_hw_$arch" "$exe"
    note "hw_test_ps2_hw_$arch"
  else
    echo "FAIL  hw_test_ps2_hw_$arch (build failed, log $OUT/build_test_ps2_hw_$arch.log)"
    tail -5 "$OUT/build_test_ps2_hw_$arch.log" | sed 's/^/        /'; fails=$((fails+1))
  fi
done

step float_params $PY tools/check_float_params.py
note float_params
step passthrough $PY tools/check_passthrough.py
grep -h "findings:" "$OUT/passthrough.log" | sed "s/^/        /"
step short_float_calls $PY tools/check_short_float_calls.py
grep -h "short calls" "$OUT/short_float_calls.log" | sed "s/^/        /"

if [ $fails -eq 0 ]; then echo "check_all: ALL PASS"; exit 0; else echo "check_all: $fails FAILED"; exit 1; fi
