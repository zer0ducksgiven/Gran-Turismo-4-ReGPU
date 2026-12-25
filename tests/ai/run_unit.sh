#!/usr/bin/env bash
# The computer drivers' unit tests: tests/ai/run_unit.sh
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
. "$ROOT/tests/host.sh"
OUT=${OUT:-${TMPDIR:-/tmp}/gt4_ai_unit}
mkdir -p "$OUT"
# shellcheck disable=SC2086
build "$OUT/test_driver_unit" -std=c++20 -O1 -g $SANITIZE -Wall -Wextra $STRICT -Wno-logical-op-parentheses -Wno-missing-field-initializers \
    -I"$ROOT/src" "$ROOT/tests/ai/test_driver_unit.cpp"
run "$OUT/test_driver_unit"
