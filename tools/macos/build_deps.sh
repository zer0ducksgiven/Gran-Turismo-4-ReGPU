#!/bin/bash
# The libraries gt4pc needs from outside the system, built from their release sources for the macOS the port supports
# (run on the Mac). Homebrew's own builds only run on the macOS version of the Mac they were installed on or newer, so
# a game linked with those doesn't start on an older one.
#   build_deps.sh            into ~/gt4deps (GT4_MAC_DEPS moves it): include, lib, licenses
# build_host.py and link_mac.py use that folder when it is there. Needs cmake, ninja and the Command Line Tools.
set -euo pipefail
SDL=3.4.22 GLSLANG=${GLSLANG:-16.7.0} CROSS=${CROSS:-1.4.370.0}
MIN=14.0 # as build_host.py and link_mac.py; .NET 10 (the launcher) asks for 14 too
P=${GT4_MAC_DEPS:-$HOME/gt4deps}
W=$P/src
LLVM=/opt/homebrew/opt/llvm/bin # as build_host.py (the Command Line Tools here have no C++ headers)
export PATH=/opt/homebrew/bin:$PATH
WANT="$SDL $GLSLANG $CROSS macos$MIN"
if [ "$(cat "$P/version.txt" 2>/dev/null)" = "$WANT" ]; then echo "build_deps: $P is up to date ($WANT)"; exit 0; fi
mkdir -p "$W" "$P/licenses"
get() { # $1 = folder, $2 = address of the release's source
    [ -d "$W/$1" ] && return
    mkdir -p "$W/$1.part"
    curl -fsSL "$2" | tar xzf - -C "$W/$1.part" --strip-components 1
    mv "$W/$1.part" "$W/$1"
}
build() { # $1 = folder, the rest = its options
    local d=$1; shift
    cmake -S "$W/$d" -B "$W/$d-build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
        -DCMAKE_OSX_DEPLOYMENT_TARGET=$MIN -DCMAKE_C_COMPILER=$LLVM/clang -DCMAKE_CXX_COMPILER=$LLVM/clang++ \
        "-DCMAKE_CXX_FLAGS=-D_LIBCPP_HAS_VENDOR_AVAILABILITY_ANNOTATIONS=1" \
        -DCMAKE_INSTALL_PREFIX="$P" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew "$@" >"$W/$d.log" 2>&1
    ninja -C "$W/$d-build" -j 6 install >>"$W/$d.log" 2>&1 || { tail -20 "$W/$d.log" >&2; exit 1; }
}
get "SDL3-$SDL" "https://github.com/libsdl-org/SDL/releases/download/release-$SDL/SDL3-$SDL.tar.gz"
get "glslang-$GLSLANG" "https://github.com/KhronosGroup/glslang/archive/refs/tags/$GLSLANG.tar.gz"
get "SPIRV-Cross-$CROSS" "https://github.com/KhronosGroup/SPIRV-Cross/archive/refs/tags/vulkan-sdk-$CROSS.tar.gz"
build "SDL3-$SDL" -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
build "glslang-$GLSLANG" -DBUILD_SHARED_LIBS=OFF -DENABLE_OPT=OFF -DENABLE_GLSLANG_BINARIES=OFF -DGLSLANG_TESTS=OFF
build "SPIRV-Cross-$CROSS" -DSPIRV_CROSS_SHARED=OFF -DSPIRV_CROSS_STATIC=ON -DSPIRV_CROSS_CLI=OFF -DSPIRV_CROSS_ENABLE_TESTS=OFF
cp "$W/SDL3-$SDL/LICENSE.txt" "$P/licenses/SDL3.txt"
cp "$W/glslang-$GLSLANG/LICENSE.txt" "$P/licenses/glslang.txt"
cp "$W/SPIRV-Cross-$CROSS/LICENSE" "$P/licenses/SPIRV-Cross.txt"
{ echo "sse2neon, https://github.com/DLTcollab/sse2neon"; echo # (a header, from Homebrew)
  awk '/^\/\*/ {on = 1; next} /^ \*\// {if (on) exit} on {sub(/^ \* ?/, ""); print}' /opt/homebrew/include/sse2neon.h; } > "$P/licenses/sse2neon.txt"
echo "$WANT" > "$P/version.txt"
ls "$P/lib"
