#!/usr/bin/env bash
# The real gearboxes without the game: tests/rygar/run_gearbox.sh [drives.csv]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
. "$ROOT/tests/host.sh"
OUT=${OUT:-${TMPDIR:-/tmp}/gt4_rygar_unit}
mkdir -p "$OUT"
# shellcheck disable=SC2086
build "$OUT/test_gearbox_unit" -std=c++20 -O1 -g $SANITIZE -Wall -Wextra $STRICT -I"$ROOT/src" "$ROOT/tests/rygar/test_gearbox_unit.cpp"
run "$OUT/test_gearbox_unit" "$@"
