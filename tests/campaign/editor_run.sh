#!/usr/bin/env bash
# The campaign editor's tests (src/hal/campaign/editor): protocol lines in, views and written INI files checked, over
# a hand-made catalog. `editor_run.sh disc <image> <mods folder>` builds the helper itself and runs it on stdin.
# GT4_TEST_OUT: keep the objects there and build only what changed (headers: remove the folder).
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
        [ -f "$OUT/z_$f.o" ] || "$HOST" -x c -O1 -w -I"$ZSRC" -I"$ZBUILD" -c "$ZSRC/$f.c" -o "$OUT/z_$f.o"
        ZLIB+=("$OUT/z_$f.o")
    done
else ZLIB=(-lz); fi

E=$ROOT/src/hal/campaign/editor
SOURCES=("$ROOT"/src/hal/campaign/core/*.cpp "$E"/shim.cpp "$E"/server.cpp "$E"/creator*.cpp)
if [ -f "$E/event_creator.cpp" ]; then SOURCES+=("$E"/event_*.cpp); else SOURCES+=("$ROOT/tests/campaign/editor_stub.cpp"); fi
if [ "${1:-}" = disc ]; then
    SOURCES+=("$E/shim_disc.cpp" "$ROOT/tests/campaign/editor_main.cpp")
    SOURCES+=("$ROOT"/src/hal/campaign/{catalog,disc}.cpp "$ROOT"/src/hal/gt4r/*.cpp "$ROOT"/src/disc/{iso9660,core_gt4}.cpp)
    NAME=editor_helper
else
    SOURCES+=("$ROOT/tests/campaign/editor_test.cpp")
    NAME=editor_test
fi
OBJS=()
pids=()
for f in "${SOURCES[@]}"; do
    o=$OUT/$(basename "$(dirname "$f")")_$(basename "$f" .cpp).o
    OBJS+=("$o")
    if [ -f "$o" ] && [ "$o" -nt "$f" ]; then continue; fi
    case $f in */src/disc/*|*/src/hal/gt4r/*) warn=(-w) ;; *) warn=(-Wall -Wextra $STRICT) ;; esac # (the game's own files)
    nice -n 19 "$HOST" "${FLAGS[@]}" -O1 "${warn[@]}" -c "$f" -o "$o" & pids+=($!)
    while [ "$(jobs -rp | wc -l)" -ge 3 ]; do wait -n || true; done
done
for p in ${pids[@]+"${pids[@]}"}; do wait "$p"; done
build "$OUT/$NAME" "${OBJS[@]}" "${ZLIB[@]}"
if [ "${1:-}" = disc ]; then run "$OUT/$NAME" "$2" "$3"; else run "$OUT/$NAME"; fi
