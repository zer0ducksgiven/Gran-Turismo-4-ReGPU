#!/usr/bin/env bash
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
. "$ROOT/tests/host.sh"
OUT=${OUT:-${TMPDIR:-/tmp}/gt4_auto_unit}
mkdir -p "$OUT"
build "$OUT/test_automation_unit" -std=c++20 -O2 -Wall -Wextra $STRICT "$ROOT/tests/automation/test_automation_unit.cpp"
run "$OUT/test_automation_unit"
