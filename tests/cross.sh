# For the test scripts that build and run a small Windows program (sourced, after ROOT is set): on Windows for 32 and
# 64 bit, on Linux for 64 bit with the toolchain linux/build.sh fetches, through Proton (tools/host_toolchain.py).
#   py ARGS...            Python, with the tools' packages once `tools/dev setup` ran
#   ARCHES                the targets that can be built and run here
#   cross ARCH ARGS...    clang for that target
#   run PROGRAM ARGS...   runs what it built
py() {
    if [ -n "${GT4_PYTHON:-}" ]; then "$GT4_PYTHON" "$@"
    elif [ -x "$ROOT/build/venv/bin/python3" ]; then "$ROOT/build/venv/bin/python3" "$@"
    elif [ -x "$ROOT/build/venv/Scripts/python.exe" ]; then "$ROOT/build/venv/Scripts/python.exe" "$@"
    elif [ "${OS:-}" = Windows_NT ] && command -v py >/dev/null 2>&1; then command py -3 "$@"
    elif command -v python3 >/dev/null 2>&1; then python3 "$@"
    else python "$@"; fi
}
cross() { py -B "$ROOT/tools/host_toolchain.py" clang "$@"; }
run() { py -B "$ROOT/tools/host_toolchain.py" run "$@"; }
ARCHES=$(py -B "$ROOT/tools/host_toolchain.py" arches | tr -d '\r')
[ "${ARCHES#*i686}" != "$ARCHES" ] || echo "SKIP i686: no 32-bit Windows libraries here (tools/winsdk is x64 only); it is built and run on Windows"
