#!/bin/sh
# As build_rt_reflect.cmd, on Linux: compiles src/host/rt_reflect.hlsl into src/host/rt_reflect_vs.h, rt_reflect_ps.h and rt_shade_ps.h.
# Needs dxc (github.com/microsoft/DirectXShaderCompiler, a release's Linux archive), in PATH or DXC=/path/to/bin/dxc.
set -e
DXC=${DXC:-dxc}
cd "$(dirname "$0")/../src/host"
command -v "$DXC" > /dev/null || { echo "build_rt_reflect.sh: no dxc: set DXC=/path/to/bin/dxc" >&2; exit 1; }
"$DXC" -nologo -T vs_6_5 -E VSMain -O3 -Fh rt_reflect_vs.h -Vn kRtReflectVS rt_reflect.hlsl
"$DXC" -nologo -T ps_6_5 -E RtPS -O3 -Fh rt_reflect_ps.h -Vn kRtReflectPS rt_reflect.hlsl
"$DXC" -nologo -T ps_6_5 -E ShadePS -O3 -Fh rt_shade_ps.h -Vn kRtShadePS rt_reflect.hlsl
# Windows refuses a shader without its signature (the 16 bytes after "DXBC"), which dxc leaves out when it can't find libdxil.so
python3 - rt_reflect_vs.h rt_reflect_ps.h rt_shade_ps.h <<'PY'
import re, sys
for name in sys.argv[1:]:
    code = bytes(int(b, 16) for b in re.findall(r"0x[0-9a-f]{2}\b", open(name).read().split("[] = {")[1]))
    if code[:4] != b"DXBC" or not any(code[4:20]):
        sys.exit(f"{name}: not signed (libdxil.so beside dxc's libraries?)")
    text = open(name, "rb").read().replace(b"\r\n", b"\n")  # (dxc writes Windows' line ends)
    open(name, "wb").write(text)
PY
echo "built rt_reflect_vs.h, rt_reflect_ps.h, rt_shade_ps.h"
