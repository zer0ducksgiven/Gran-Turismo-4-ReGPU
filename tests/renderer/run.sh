#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT

# Prefer a native host C++20 compiler when available with standard library headers.
host_cxx="${CXX:-clang++}"
use_native=0
if command -v "$host_cxx" >/dev/null 2>&1; then
    if printf '#include <vector>\nint main(){return 0;}\n' | "$host_cxx" -std=c++20 -x c++ - -o "$out/probe" >/dev/null 2>&1; then
        use_native=1
    fi
fi

if [ "$use_native" -eq 1 ]; then
    for test in tests/renderer/*.cpp; do
        "$host_cxx" -std=c++20 -msse4.1 -fms-extensions -Isrc -Wall -Wextra -Werror "$test" -o "$out/check"
        "$out/check"
    done
    exit 0
fi

# Fallback: compile with the bundled clang-cl + Windows SDK and run under Proton in an isolated prefix.
clang_cl="tools/llvm/bin/clang-cl"
if [ ! -x "$clang_cl" ] || [ ! -d "tools/winsdk" ]; then
    echo "run.sh: no usable host C++ compiler and no bundled tools/llvm + tools/winsdk" >&2
    exit 1
fi
proton="${PROTON:-}"
if [ -z "$proton" ]; then
    for name in "Proton - Experimental" "Proton 11.0" "Proton 10.0" "Proton 9.0"; do
        for base in "$HOME/.local/share/Steam" "$HOME/.steam/steam" "$HOME/.steam/root"; do
            if [ -x "$base/steamapps/common/$name/proton" ]; then
                proton="$base/steamapps/common/$name/proton"
                break 2
            fi
        done
    done
fi
if [ -z "$proton" ]; then
    echo "run.sh: Proton not found for clang-cl fallback (set PROTON=/path/to/proton)" >&2
    exit 1
fi

compat="${GT4_UNIT_COMPAT:-$out/compat}"
mkdir -p "$compat"
for test in tests/renderer/*.cpp; do
    base=$(basename "$test" .cpp)
    "$clang_cl" --target=x86_64-pc-windows-msvc /std:c++20 /EHsc /O2 -msse4.1 \
        -D_CRT_SECURE_NO_WARNINGS -Isrc \
        -imsvc tools/winsdk/crt/include -imsvc tools/winsdk/sdk/include/ucrt \
        -imsvc tools/winsdk/sdk/include/um -imsvc tools/winsdk/sdk/include/shared \
        -Wno-msvc-not-found -fuse-ld=lld-link \
        "$test" -Fo:"$out/$base.obj" -Fe:"$out/$base.exe" \
        /link /LIBPATH:tools/winsdk/crt/lib/x86_64 \
              /LIBPATH:tools/winsdk/sdk/lib/ucrt/x86_64 \
              /LIBPATH:tools/winsdk/sdk/lib/um/x86_64 >/dev/null
    STEAM_COMPAT_CLIENT_INSTALL_PATH="$HOME/.local/share/Steam" \
        STEAM_COMPAT_DATA_PATH="$compat" \
        "$proton" run "$out/$base.exe"
done
