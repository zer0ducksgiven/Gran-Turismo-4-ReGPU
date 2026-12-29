#!/usr/bin/env bash
# The driver's clutch pedal (src/game/include/gt4port_clutch.h) against a toy engine and car: tests/clutch/run_unit.sh
# (the header is built as the game builds it, C++14, so it has to stay valid there)
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
. "$ROOT/tests/host.sh"
OUT=${OUT:-${TMPDIR:-/tmp}/gt4_clutch_unit}
mkdir -p "$OUT"
# (-ffp-contract=off: the game's race code is built without fused multiply-adds)
# shellcheck disable=SC2086
build "$OUT/test_pedal_clutch" -std=gnu++14 -O1 -g $SANITIZE -Wall -Wextra $STRICT -ffp-contract=off "$ROOT/tests/clutch/test_pedal_clutch.cpp"
run "$OUT/test_pedal_clutch"
