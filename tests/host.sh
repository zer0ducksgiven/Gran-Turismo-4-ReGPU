# For the unit tests that are plain C++ (sourced, after ROOT is set): this computer's compiler, wherever it is.
#   build PROGRAM ARGS...   compiles and links; every path in ARGS whole
#   run PROGRAM ARGS...     runs it
#   SANITIZE                the flags for the address and undefined behaviour sanitizers, where they work (not on Windows)
# The compiler: CXX, clang++ or g++; on Windows the build's own clang (tools\llvm); else a container with one (podman,
# tests/Containerfile), whose folder for PROGRAM is shared and the checkout read-only. GT4_TEST_WINDOWS=1, on Linux: the
# Windows programs these are on Windows, to see that they build there too.
SANITIZE="-fsanitize=address,undefined -fno-sanitize-recover=undefined"
HOST=
for c in "${CXX:-clang++}" g++; do
    if command -v "$c" >/dev/null 2>&1 && printf '#include <vector>\nint main(){}\n' | "$c" -std=c++20 -x c++ -fsyntax-only - 2>/dev/null; then HOST=$c; break; fi
done
if [ "${OS:-}" = Windows_NT ]; then
    SANITIZE=
    [ -n "$HOST" ] || HOST=$ROOT/tools/llvm/bin/clang++.exe
    build() { local out=$1; shift; "$HOST" -D_CRT_SECURE_NO_WARNINGS -D_USE_MATH_DEFINES -DNOMINMAX "$@" -o "$out.exe"; }
    run() { local program=$1; shift; "$program.exe" "$@"; }
elif [ -n "${GT4_TEST_WINDOWS:-}" ]; then # on Linux: as Windows programs, with the build's own clang, through Proton
    . "$ROOT/tests/cross.sh"
    SANITIZE=
    build() { local out=$1; shift; cross x86_64 -D_CRT_SECURE_NO_WARNINGS -D_USE_MATH_DEFINES -DNOMINMAX "$@" -o "$out.exe"; }
    run() { local program=$1; shift; py -B "$ROOT/tools/host_toolchain.py" run "$program.exe" "$@"; }
elif [ -n "$HOST" ]; then
    probe=$(mktemp)
    # shellcheck disable=SC2086
    if ! printf 'int main(){}\n' | "$HOST" $SANITIZE -x c++ - -o "$probe" 2>/dev/null; then
        SANITIZE=
        echo "without the sanitizers: $HOST has no libraries for them here (Debian, Ubuntu: libclang-rt-dev)"
    fi
    rm -f "$probe"
    build() { local out=$1; shift; "$HOST" "$@" -o "$out"; }
    run() { "$@"; }
elif command -v podman >/dev/null 2>&1; then
    IMAGE=gt4regpu-build # (an image somebody made for the whole build has the compiler too)
    podman image exists $IMAGE || IMAGE=gt4regpu-tests
    if ! podman image exists $IMAGE; then
        echo "no C++ compiler here: making a container with one (once)" >&2
        podman build -q -t $IMAGE -f "$ROOT/tests/Containerfile" "$ROOT/tests" >&2 || exit 1
    fi
    inside() { local dir; dir=$(dirname "$1"); shift; podman run --rm --security-opt label=disable -v "$ROOT:$ROOT:ro" -v "$dir:$dir" -w "$ROOT" $IMAGE "$@"; }
    build() { local out=$1; shift; inside "$out" clang++ "$@" -o "$out"; }
    run() { inside "$1" "$@"; }
else
    echo "no C++ compiler for the unit tests: install clang++, g++ or podman" >&2
    exit 1
fi
