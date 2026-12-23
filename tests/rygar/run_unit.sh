#!/usr/bin/env bash
# Rygar Edition's unit tests: tests/rygar/run_unit.sh [GT4.iso]. With the disc also what each of its events is.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
OUT=${OUT:-/tmp/gt4_rygar_unit}
mkdir -p "$OUT"
DISC=${1:-${GT4_DISC:-}}
NAMES=
if [ -n "$DISC" ]; then
    NAMES="$OUT/races.txt"
    python3 -B -c "import sys; sys.path.insert(0, '$ROOT/tools'); import specdb; print('\n'.join(map(str, specdb.DB(sys.argv[1]).ids('RACE'))))" "$DISC" > "$NAMES"
    python3 -B "$ROOT/tests/rygar/unit_files.py" "$DISC" "$OUT"
    NAMES="$NAMES $OUT"
fi
BUILD="-std=c++20 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Wno-logical-op-parentheses -Wno-missing-field-initializers -I$ROOT/src $ROOT/tests/rygar/test_rules_unit.cpp -o $OUT/test_rules_unit"
CXX=${CXX:-$(command -v clang++ || command -v g++ || true)}
if [ -n "$CXX" ]; then
    "$CXX" $BUILD && "$OUT/test_rules_unit" $NAMES
else
    podman run --rm --security-opt label=disable -v "$ROOT:$ROOT:ro" -v "$OUT:$OUT" gt4regpu-build bash -c "clang++ $BUILD && $OUT/test_rules_unit $NAMES"
fi
