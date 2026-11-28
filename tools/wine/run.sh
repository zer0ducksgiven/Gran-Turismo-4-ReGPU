#!/bin/bash
# One gt4pc run under Wine (after setup.sh). Usage: run.sh OUT-DIR SECONDS [game args, e.g. --race]
# Env: EXE (default the build/WineTest exe, else build/Release), SHOW=1 for a visible window
# (WSLg) instead of a hidden scripted run, GT4_* passed through (GT4_RENDER_SCALE=1 is quicker on
# the software Vulkan device). Copies the reference memory card; never touches the user's cards.
B=~/gt4linux
OUT=${1:-$B/run1}; SECS=${2:-60}; shift 2
EXE=${EXE:-/mnt/d/GT4/build/WineTest/gt4pc.exe}; [ -f "$EXE" ] || EXE=/mnt/d/GT4/build/Release/gt4pc.exe
rm -rf "$OUT"; mkdir -p "$OUT/app" "$OUT/mc"
cp "$EXE" "$OUT/app/gt4pc.exe"
[ -f /mnt/d/GT4/build/Release/gt4.ini ] && cp /mnt/d/GT4/build/Release/gt4.ini "$OUT/app/"
cp -r /mnt/d/GT4/port_mc_ref/port0/. "$OUT/mc/"
export WINEPREFIX=$B/prefix WINEDEBUG=-all,err+module VKD3D_DEBUG=warn DXVK_LOG_LEVEL=warn
# lavapipe (software); the GPU is not reachable as Vulkan from WSL2 with stock Mesa
export VK_ICD_FILENAMES=${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}
export GT4_MEMCARD="Z:$OUT/mc" GT4_LOG_SYNC=1 GT4_PROF=${GT4_PROF:-100000}
[ "$SHOW" = 1 ] || export GT4_HIDDEN=1 GT4_RUN_SECONDS=$SECS GT4_SHOT=${GT4_SHOT:-30,45,58}
cd "$OUT/app"
start=$(date +%s)
timeout $((SECS * 4 + 120)) wine gt4pc.exe --boot "Z:\mnt\d\GT4\SCUS-97328 (1.01).iso" "$@" > "$OUT/wine.log" 2>&1
echo "exit $? after $(( $(date +%s) - start )) s; log $OUT/wine.log, pictures in $OUT/app"
grep -E "FATAL|crash:|unknown VIFcode|not acknowledged" "$OUT/wine.log" | head -5
