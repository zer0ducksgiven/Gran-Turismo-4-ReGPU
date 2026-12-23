#!/usr/bin/env bash
# Build and run tests/shadercompiler/test_shader_compiler.cpp (src/host/shader_compiler.h) with the host's C++ compiler:
# the header has no Windows dependency. GT4_D3DCOMPILER_MS and GT4_D3DCOMPILER_WINE add the real DLLs to the checks.
# Nothing is written into the repo: the program goes to $OUT (default $TMPDIR/gt4_shadercompiler).
set -eu
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
. "$ROOT/tests/host.sh"
OUT="${OUT:-${TMPDIR:-/tmp}/gt4_shadercompiler}"
mkdir -p "$OUT"
build "$OUT/test_shader_compiler" -std=c++20 -O1 -Wall -Wextra $STRICT -I"$ROOT/src" "$ROOT/tests/shadercompiler/test_shader_compiler.cpp"
run "$OUT/test_shader_compiler"
