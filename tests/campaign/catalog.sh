#!/usr/bin/env bash
# The disc reader of the campaign editor (src/hal/campaign/disc.cpp, catalog.cpp) against the user's own disc:
# GT4_DISC=<image>, else the first argument; without one the test says it is skipped. Windows only (the disc reader is).
# GT4_TEST_OUT: keep the build there.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
[ "${OS:-}" = Windows_NT ] || { echo "catalog: the disc reader is Windows only here, skipped"; exit 0; }
. "$ROOT/tests/host.sh"
if [ -n "${GT4_TEST_OUT:-}" ]; then OUT=$GT4_TEST_OUT; mkdir -p "$OUT"; else OUT=$(mktemp -d); trap 'rm -rf "$OUT"' EXIT; fi
ZSRC=; ZBUILD=
for d in "$ROOT"/build/*/_deps/zlib-src; do
    if [ -f "$d/zlib.h" ] && [ -f "${d%-src}-build/zconf.h" ]; then ZSRC=$d; ZBUILD=${d%-src}-build; break; fi
done
[ -n "$ZSRC" ] || { echo "catalog: needs the build's zlib (build/*/_deps)"; exit 1; }
FLAGS=(-std=c++20 -O2 -DNOMINMAX -D_CRT_SECURE_NO_WARNINGS -I"$ROOT/src" -I"$ZSRC" -I"$ZBUILD")
OBJS=()
for f in adler32 compress crc32 deflate inffast inflate inftrees trees uncompr zutil; do
    nice -n 19 "$HOST" -x c -O1 -w -I"$ZSRC" -I"$ZBUILD" -c "$ZSRC/$f.c" -o "$OUT/z_$f.o"
    OBJS+=("$OUT/z_$f.o")
done
for f in "$ROOT"/src/hal/campaign/core/*.cpp "$ROOT"/src/hal/campaign/{catalog,disc}.cpp "$ROOT"/src/hal/gt4r/*.cpp \
         "$ROOT"/src/disc/{iso9660,core_gt4}.cpp "$ROOT"/tests/campaign/catalog_test.cpp; do
    d=$(basename "$(dirname "$f")")
    o=$OUT/${d}_$(basename "$f" .cpp).o
    nice -n 19 "$HOST" "${FLAGS[@]}" -w -c "$f" -o "$o" &
    OBJS+=("$o")
    while [ "$(jobs -rp | wc -l)" -ge 3 ]; do wait -n; done
done
for p in $(jobs -rp); do wait "$p"; done
build "$OUT/catalog_test" "${OBJS[@]}"
run "$OUT/catalog_test" "${1:-${GT4_DISC:-}}" ${2:+"$2"}
