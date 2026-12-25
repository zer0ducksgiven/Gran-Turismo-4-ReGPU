#!/bin/bash
# One-shot guard: runs every foundation test and checker (several at once), prints one result line each, exits
# non-zero if any failed. Usage: bash tools/check_all.sh, or tools/dev test check. On Windows in Git Bash; on Linux
# the 32-bit programs are left out (tests/cross.sh).
# The report-only checkers (all overrides' struct offsets, float params, passthrough, short float calls) run read-only (no --fix);
# they fail the guard only if they crash. Their finding counts are printed so a later task can
# compare them with the baseline.
# (An override that does something new touches fields the original doesn't: C-ONLY in the struct offsets is no fault by itself.)
# tests/hw/test_guest_types.cpp is built and run (32 and 64 bit) by check_64bit.py --selftest.
cd "$(dirname "$0")/.." || exit 2
ROOT=$PWD
. tests/cross.sh
OUT="${TMPDIR:-/tmp}/check_all"
rm -rf "$OUT"
mkdir -p "$OUT"
fails=0

# job NAME CMD...   runs it in the background: output to $OUT/NAME.log, exit code to $OUT/NAME.rc
job() {
  local name="$1"; shift
  while [ "$(jobs -rp | wc -l)" -ge "${CHECK_JOBS:-6}" ]; do wait -n; done
  { SECONDS=0; "$@" >"$OUT/$name.log" 2>&1; echo $? $SECONDS >"$OUT/$name.rc"; } &
}
# result NAME [PATTERN]   waits for it and prints its PASS/FAIL line, then the log's lines with PATTERN (default: the last)
result() {
  while [ ! -s "$OUT/$1.rc" ] && [ -n "$(jobs -rp)" ]; do sleep 0.1; done
  local rc took; read -r rc took <"$OUT/$1.rc" || rc="?"
  if [ "$rc" = 0 ]; then
    echo "PASS  $1  ($took s)"
    if [ -n "${2:-}" ]; then grep -h "$2" "$OUT/$1.log"; else tail -n 1 "$OUT/$1.log"; fi | sed 's/^/        /'
  else
    echo "FAIL  $1 (exit $rc, log $OUT/$1.log)"; tail -5 "$OUT/$1.log" | sed 's/^/        /'; fails=$((fails+1))
  fi
}

ps2_hw() {
  cross "$1" -x c++ -std=c++17 -DPS2_HW_SELFTEST tests/hw/test_ps2_hw.cpp -o "$OUT/test_ps2_hw_$1.exe" && run "$OUT/test_ps2_hw_$1.exe"
}
# the addresses' citations are looked up in local copies of the documents (docs/HANDOVER.md, References)
cited=--no-md # (the table in docs/audit is written by a run of its own)
[ -f ref_src/ps2tek/ps2tek.html ] || { cited="$cited --skip-citations"; echo "SKIP  hw_addresses' citations (no ref_src/ps2tek here)"; }

job 64bit_selftest py tools/check_64bit.py --selftest
job struct_offsets_all_overrides py tools/check_struct_offsets.py --all-overrides
job struct_offsets_selftest py tools/check_struct_offsets.py --selftest
for t in float divconv intctrl; do job "vumath_build_$t" bash "tests/vumath/build_$t.sh"; done
# the translator's packed VU code against the scalar form it replaced (bit-identical)
job vu1_packed bash tests/hw/build_vu1_packed.sh
job hw_addresses py tools/check_hw_addresses.py $cited
for arch in $ARCHES; do job "hw_test_ps2_hw_$arch" ps2_hw "$arch"; done
job float_params py tools/check_float_params.py
job passthrough py tools/check_passthrough.py
job short_float_calls py tools/check_short_float_calls.py

for t in float divconv intctrl; do result "vumath_build_$t" "IDENTICAL\|ALL PASS\|identical"; done
result vu1_packed
result struct_offsets_selftest
result struct_offsets_all_overrides '^mismatches:'
result hw_addresses '^RESULT'
result 64bit_selftest
for arch in $ARCHES; do result "hw_test_ps2_hw_$arch"; done
result float_params
result passthrough "findings:"
result short_float_calls "short calls"

if [ $fails -eq 0 ]; then echo "check_all: ALL PASS"; exit 0; else echo "check_all: $fails FAILED"; exit 1; fi
