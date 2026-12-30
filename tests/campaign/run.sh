#!/usr/bin/env bash
# The campaign library's tests (src/hal/campaign/core) over a hand-made catalog; no disc needed. tests/host.sh finds the
# compiler; zlib's sources are the build's own (build/*/_deps), else the system's -lz.
# GT4_TEST_OUT: keep the build there (only what changed is not tracked: everything is built again).
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
. "$ROOT/tests/host.sh"
if [ -n "${GT4_TEST_OUT:-}" ]; then OUT=$GT4_TEST_OUT; mkdir -p "$OUT"; else OUT=$(mktemp -d); trap 'rm -rf "$OUT"' EXIT; fi
ZSRC=; ZBUILD=
for d in "$ROOT"/build/*/_deps/zlib-src; do
    if [ -f "$d/zlib.h" ] && [ -f "${d%-src}-build/zconf.h" ]; then ZSRC=$d; ZBUILD=${d%-src}-build; break; fi
done
FLAGS=(-std=c++20 -DNOMINMAX -D_CRT_SECURE_NO_WARNINGS -I"$ROOT/src")
ZLIB=()
if [ -n "$ZSRC" ]; then
    FLAGS+=(-I"$ZSRC" -I"$ZBUILD")
    for f in adler32 compress crc32 deflate inffast inflate inftrees trees uncompr zutil; do
        "$HOST" -x c -O1 -w -I"$ZSRC" -I"$ZBUILD" -c "$ZSRC/$f.c" -o "$OUT/z_$f.o"
        ZLIB+=("$OUT/z_$f.o")
    done
fi
OBJS=()
for f in "$ROOT"/src/hal/campaign/core/*.cpp "$ROOT"/tests/campaign/core_test.cpp; do
    o=$OUT/$(basename "$f" .cpp).o
    nice -n 19 "$HOST" "${FLAGS[@]}" -Wall -Wextra $STRICT -c "$f" -o "$o" &
    OBJS+=("$o")
    while [ "$(jobs -rp | wc -l)" -ge 3 ]; do wait -n; done
done
while [ "$(jobs -rp | wc -l)" -gt 0 ]; do wait -n; done
if [ -n "$ZSRC" ]; then build "$OUT/core_test" "${OBJS[@]}" "${ZLIB[@]}"; else build "$OUT/core_test" "${OBJS[@]}" -lz; fi
run "$OUT/core_test"
