#!/usr/bin/env bash
# The renderer's unit tests, a program each, a few at once (tests/host.sh finds the compiler).
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
. "$ROOT/tests/host.sh"
OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT
one() {
    build "$OUT/$1" -std=c++20 -msse4.1 -fms-extensions -I"$ROOT/src" -Wall -Wextra $STRICT "$ROOT/tests/renderer/$1.cpp" && run "$OUT/$1"
}
for test in "$ROOT"/tests/renderer/*.cpp; do
    name=$(basename "$test" .cpp)
    while [ "$(jobs -rp | wc -l)" -ge 6 ]; do wait -n; done
    { one "$name" > "$OUT/$name.log" 2>&1; echo $? > "$OUT/$name.rc"; } &
done
wait
bad=0
for test in "$ROOT"/tests/renderer/*.cpp; do
    name=$(basename "$test" .cpp)
    if [ "$(cat "$OUT/$name.rc")" = 0 ]; then echo "PASS  $name"; else echo "FAIL  $name"; bad=1; fi
    sed 's/^/        /' "$OUT/$name.log"
done
exit $bad
