#!/bin/bash
# tools/engine-lab/build.sh OUT.exe: the sound lab (needs LLVM's clang++ and the Windows SDK)
set -e
D=$(cd "$(dirname "$0")" && pwd); OUT=${1:?where to put the program}; T=$(mktemp -d)
{ printf 'R"PAGE('; head -c 15000 "$D/page.html"; printf ')PAGE" R"PAGE('; tail -c +15001 "$D/page.html"; printf ')PAGE"\n'; } > "$T/page.inc"
"/c/Program Files/LLVM/bin/clang++.exe" -O2 -march=x86-64-v2 -std=c++20 -D_CRT_SECURE_NO_WARNINGS -I "$(cygpath -m "$T")" "$(cygpath -m "$D/main.cpp")" -o "$(cygpath -m "$OUT")" \
  -lws2_32 -lwinmm -lshell32 -luser32 -Xlinker /SUBSYSTEM:${SUBSYSTEM:-WINDOWS}
rm -f "$T/page.inc"; rmdir "$T"
