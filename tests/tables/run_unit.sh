#!/usr/bin/env bash
# The game's reader of its car and event tables: tests/tables/run_unit.sh [GT4.iso]. With the disc also every table on it.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
. "$ROOT/tests/host.sh"
OUT=${OUT:-${TMPDIR:-/tmp}/gt4_tables_unit}
mkdir -p "$OUT"
DISC=${1:-${GT4_DISC:-}}
FILES=()
if [ -n "$DISC" ]; then
    rm -rf "$OUT/dbt"
    mkdir "$OUT/dbt"
    "${GT4_PYTHON:-python3}" -B - "$ROOT/tools" "$DISC" "$OUT/dbt" <<'PY'
import os, sys
sys.path.insert(0, sys.argv[1])
import specdb
db = specdb.DB(sys.argv[2])
for name in db.files:
    if name.endswith('.dbt'):
        with open(os.path.join(sys.argv[3], name.replace('/', '_')), 'wb') as f:
            f.write(db.raw(name))
PY
    FILES=("$OUT/dbt")
fi
# shellcheck disable=SC2086
build "$OUT/test_tables" -std=c++20 -O1 -g $SANITIZE -Wall -Wextra $STRICT -I"$ROOT/src" "$ROOT/tests/tables/test_tables.cpp"
run "$OUT/test_tables" ${FILES[@]+"${FILES[@]}"}
