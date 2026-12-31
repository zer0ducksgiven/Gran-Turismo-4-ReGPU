#!/usr/bin/env bash
# What is made of a car mod's files, without the game: tests/mods/run_unit.sh
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
. "$ROOT/tests/host.sh"
OUT=${OUT:-${TMPDIR:-/tmp}/gt4_mods_unit}
mkdir -p "$OUT"
# shellcheck disable=SC2086
build "$OUT/test_mods" -std=c++20 -O1 -g $SANITIZE -Wall -Wextra $STRICT -I"$ROOT/src" "$ROOT/tests/mods/test_mods.cpp" "${SIMPLIFY:-$ROOT/src/hal/mod_simplify.cpp}"
run "$OUT/test_mods"
