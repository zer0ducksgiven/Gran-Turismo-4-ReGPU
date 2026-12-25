#!/usr/bin/env bash
# What the game sees of a player's presses (src/host/pad_latch.h): tests/pad/run_unit.sh
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
. "$ROOT/tests/host.sh"
OUT=${OUT:-${TMPDIR:-/tmp}/gt4_pad_unit}
mkdir -p "$OUT"
# shellcheck disable=SC2086
build "$OUT/test_pad_latch" -std=c++20 -O1 -g $SANITIZE -Wall -Wextra $STRICT -I"$ROOT/src" "$ROOT/tests/pad/test_pad_latch.cpp"
run "$OUT/test_pad_latch"
