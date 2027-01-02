#!/usr/bin/env bash
# The co-op port opener against pretend routers on this PC (Windows only: the program uses its sockets)
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
. "$ROOT/tests/host.sh"
[ "${OS:-}" = Windows_NT ] || { echo "skipped: Windows only"; exit 0; }
OUT=${OUT:-${TMPDIR:-/tmp}/gt4_coop_unit}
mkdir -p "$OUT"
build "$OUT/port_main" -std=c++20 -O2 -Wall -Wextra $STRICT -I"$ROOT/src" "$ROOT/tests/coop/port_main.cpp" "$ROOT/src/hal/coop_port.cpp" -lws2_32 -liphlpapi
py -3 "$ROOT/tests/coop/port_test.py" "$OUT/port_main.exe"
