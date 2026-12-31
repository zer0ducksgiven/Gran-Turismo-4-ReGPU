#!/usr/bin/env bash
# Rygar Edition's unit tests: tests/rygar/run_unit.sh [GT4.iso]. With the disc also what each of its events is.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
. "$ROOT/tests/host.sh"
OUT=${OUT:-${TMPDIR:-/tmp}/gt4_rygar_unit}
mkdir -p "$OUT"
DISC=${1:-${GT4_DISC:-}}
NAMES=
if [ -n "$DISC" ]; then
    NAMES="$OUT/races.txt"
    "${GT4_PYTHON:-python3}" -B -c "import sys; sys.path.insert(0, '$ROOT/tools'); import specdb; print('\n'.join(map(str, specdb.DB(sys.argv[1]).ids('RACE'))))" "$DISC" > "$NAMES"
    "${GT4_PYTHON:-python3}" -B "$ROOT/tests/rygar/unit_files.py" "$DISC" "$OUT"
    NAMES="$NAMES $OUT"
fi
# shellcheck disable=SC2086
build "$OUT/test_rules_unit" -std=c++20 -O1 -g $SANITIZE -Wall -Wextra $STRICT -Wno-logical-op-parentheses -Wno-missing-field-initializers \
    -I"$ROOT/src" "$ROOT/tests/rygar/test_rules_unit.cpp"
# shellcheck disable=SC2086
run "$OUT/test_rules_unit" $NAMES
# shellcheck disable=SC2086
build "$OUT/test_tyres_unit" -std=c++20 -O1 -g $SANITIZE -Wall -Wextra $STRICT -I"$ROOT/src" "$ROOT/tests/rygar/test_tyres_unit.cpp"
run "$OUT/test_tyres_unit"
# shellcheck disable=SC2086
build "$OUT/test_car_photo_unit" -std=c++20 -O1 -g $SANITIZE -Wall -Wextra $STRICT -I"$ROOT/src" "$ROOT/tests/rygar/test_car_photo_unit.cpp" "$ROOT/src/hal/rygar/car_photos_develop.cpp"
run "$OUT/test_car_photo_unit"
