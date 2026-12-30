#!/usr/bin/env bash
# The engine simulator's tests: tests/rygar/run_engine_sim.sh. Its tables are what their data says, and every car is heard with every kind of part.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
. "$ROOT/tests/host.sh"
OUT=${OUT:-${TMPDIR:-/tmp}/gt4_engine_sim}
mkdir -p "$OUT"
"${GT4_PYTHON:-python3}" -B "$ROOT/tools/engine-sim/tables.py" --check
# (once more beside it, a few cars, with the sanitizers)
safe() {
    # shellcheck disable=SC2086
    build "$OUT/test_engine_sim_safe" -std=c++20 -O1 -g $SANITIZE -DFEW -Wall -Wextra $STRICT -I"$ROOT/src" "$ROOT/tests/rygar/test_engine_sim.cpp"
    run "$OUT/test_engine_sim_safe"
}
other=
if [ -n "$SANITIZE" ]; then
    safe &
    other=$!
fi
# shellcheck disable=SC2086
build "$OUT/test_engine_sim" -std=c++20 -O2 -Wall -Wextra $STRICT -I"$ROOT/src" "$ROOT/tests/rygar/test_engine_sim.cpp"
run "$OUT/test_engine_sim"
if [ -n "$other" ]; then wait "$other"; fi
