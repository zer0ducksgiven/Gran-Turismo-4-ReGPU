#!/usr/bin/env bash
# The launcher's tests: its settings and the mods it installs (needs .NET 10, or podman) and its pages (page.mjs: needs Node and Chrome).
set -euo pipefail
cd "$(dirname "$0")/../.."
python3 tools/evo_features.py --check
python3 tools/module_features.py --check
OUT=$(mktemp -d); trap 'rm -rf "$OUT"' EXIT
RUN="dotnet run --project tests/launcher/settings.csproj --artifacts-path"
if command -v dotnet >/dev/null; then $RUN "$OUT" -- "$PWD/docs/sample-mod/Longer Sundays"; else
    podman run --rm -v "$PWD:/src:ro,z" -v gt4-nuget:/root/.nuget -w /src mcr.microsoft.com/dotnet/sdk:10.0 $RUN /tmp/out -- "/src/docs/sample-mod/Longer Sundays"
fi
node tests/launcher/page.mjs "$@"
