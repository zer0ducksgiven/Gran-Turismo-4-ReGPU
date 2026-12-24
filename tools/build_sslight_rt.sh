#!/bin/sh
# As build_sslight_rt.cmd, on Linux: compiles src/host/sslight_rt.hlsl into src/host/sslight_rt_vs.h and sslight_rt_ps.h.
# Needs dxc (github.com/microsoft/DirectXShaderCompiler, a release's Linux archive), in PATH or DXC=/path/to/bin/dxc.
set -e
DXC=${DXC:-dxc}
cd "$(dirname "$0")/../src/host"
command -v "$DXC" > /dev/null || { echo "build_sslight_rt.sh: no dxc: set DXC=/path/to/bin/dxc" >&2; exit 1; }
"$DXC" -nologo -T vs_6_5 -E VSMain -O3 -Fh sslight_rt_vs.h -Vn kSsRtVS sslight_rt.hlsl
"$DXC" -nologo -T ps_6_5 -E RtPS -O3 -Fh sslight_rt_ps.h -Vn kSsRtPS sslight_rt.hlsl
# Windows refuses a shader without its signature (the 16 bytes after "DXBC"), which dxc leaves out when it can't find libdxil.so
python3 - sslight_rt_vs.h sslight_rt_ps.h <<'PY'
import re, sys
for name in sys.argv[1:]:
    code = bytes(int(b, 16) for b in re.findall(r"0x[0-9a-f]{2}\b", open(name).read().split("[] = {")[1]))
    if code[:4] != b"DXBC" or not any(code[4:20]):
        sys.exit(f"{name}: not signed (libdxil.so beside dxc's libraries?)")
    text = open(name, "rb").read().replace(b"\r\n", b"\n")  # (dxc writes Windows' line ends)
    open(name, "wb").write(text)
PY
echo "built sslight_rt_vs.h, sslight_rt_ps.h"
