#!/bin/bash
# run.sh NAME SECS [VAR=VALUE ...]: one game run under CrossOver, output in ~/gt4test/runs/NAME
CX=/Applications/CrossOver.app/Contents/SharedSupport/CrossOver
T=~/gt4test; N=$1; SECS=$2; shift 2
D=$T/runs/$N; rm -rf "$D"; mkdir -p "$D/mc"; cp -R $T/card/. "$D/mc/"
W() { echo "Z:${1//\//\\}"; }
export GT4_HIDDEN=1 GT4_AUDIO=1 GT4_RUN_SECONDS=$SECS GT4_MEMCARD="$(W "$D/mc")" GT4_LOG_DIR="$(W "$D")" GT4_INI="$(W "$D/gt4.ini")"
export WINEDLLOVERRIDES="d3dcompiler_47=n" CX_GRAPHICS_BACKEND=${CX_GRAPHICS_BACKEND:-d3dmetal}
for kv in "$@"; do export "$kv"; done
cd "$D"
/usr/bin/time -p "$CX/bin/wine" --bottle GT4ReGPU --wait-children -- "$(W "$T/game/gt4pc.exe")" --boot "$(W "$T/gt4.iso")" > "$D/wine.out" 2>&1
echo "exit $?" >> "$D/wine.out"
