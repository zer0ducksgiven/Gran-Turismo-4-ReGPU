#!/bin/bash
# The Mac zip of a release, made from this PC (Git Bash): GT4-ReGPU-Mac-<version>.zip into installer/dist, where
# build-release.ps1 adds it to SHA256SUMS.txt. The version is CMakeLists.txt's. Run it on the release's own commit, after
# tools/rebuild.sh has made build/game here (build_wsl.sh compiles those sources for the Mac).
#   GT4_MAC=user@host bash tools/macos/release_mac.sh
# The Mac needs Homebrew's cmake, ninja, llvm, python@3.12 and sse2neon, and ~/gt4deps from build_deps.sh (made here when
# missing or out of date).
set -euo pipefail
cd "$(dirname "$0")/../.."
: "${GT4_MAC:?set GT4_MAC=user@host}"
VERSION=$(sed -n 's/^project(gt4pc VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
REPO=gt4test/repo OUT=gt4release # (on the Mac, under the home folder; REPO is build_wsl.sh's)
ZIP=installer/dist/GT4-ReGPU-Mac-$VERSION.zip
mkdir -p installer/dist
rm -f "$ZIP" "$ZIP.part"
SSH="ssh -o BatchMode=yes -o ConnectTimeout=20 -o ServerAliveInterval=5"
L=$(mktemp -d)
trap 'rm -rf "$L"' EXIT
dotnet publish launcher/GT4Launcher -c Release -p:Version=$VERSION -r osx-arm64 --self-contained true -p:DebugType=none -p:DebugSymbols=false \
    "-p:PathMap=$(cygpath -w "$PWD")=/_" -o "$(cygpath -w "$L")" --nologo -v q
# nothing left there from another branch: these folders are only ever copies of a checkout's
$SSH "$GT4_MAC" "rm -rf $OUT/launcher && mkdir -p $OUT/launcher $REPO && cd $REPO && rm -rf src tools licences assets docs build/host_macos/obj"
tar cf - -C "$L" . | $SSH "$GT4_MAC" "tar xmf - -C $OUT/launcher"
tar cf - CMakeLists.txt README.md LICENSE ./*.example licences docs/MODS.md docs/sample-mod assets src/hal src/host src/native src/disc \
    src/main.cpp src/platform src/game/runtime src/game/include tools/*.py tools/macos third_party/xxhash third_party/regpu \
    third_party/silent-cheats third_party/libchdr third_party/firing-order | $SSH "$GT4_MAC" "tar xmf - -C $REPO"
GT4_SYNC_GAME=1 GT4_MAC_LINK=1 bash tools/macos/build_wsl.sh
py -3 tools/macos/check_game.py
$SSH "$GT4_MAC" "set -e; cd $REPO; export PATH=/opt/homebrew/bin:\$PATH
    bash tools/macos/build_deps.sh
    python3.12 tools/macos/link_game.py
    python3.12 tools/macos/build_host.py --force; [ \"\$(cat build/host_macos/triage.json)\" = '{}' ]
    rm -f build/host_macos/gt4pc; python3.12 tools/macos/link_mac.py
    GT4_BUILDER=$(id -un) bash tools/macos/make_mac.sh ~/$OUT build/host_macos/gt4pc ~/$OUT/launcher . $VERSION
    cp build/host_macos/gt4pc ~/$OUT/gt4pc-$VERSION-debug"
$SSH "$GT4_MAC" "cat $OUT/GT4-ReGPU-Mac-$VERSION.zip" > "$ZIP.part"
mv "$ZIP.part" "$ZIP"
ls -la "$ZIP"
