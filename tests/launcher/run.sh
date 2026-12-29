#!/usr/bin/env bash
# The launcher's tests: its settings and the mods it installs (needs .NET 10, or podman) and its pages (page.mjs: needs Node and Chrome).
set -euo pipefail
cd "$(dirname "$0")/../.."
python3 tools/evo_features.py --check
python3 tools/module_features.py --check
python3 tools/gearbox_table.py --check
OUT=$(mktemp -d); trap 'rm -rf "$OUT"' EXIT
RUN="dotnet run --project tests/launcher/settings.csproj --artifacts-path"
# the Spec II save converter (SpecIISaveTests.cs has its own entry point; "convert" works on a folder). A build
# folder of its own: another StartupObject alone doesn't rebuild.
SPECII="--property:StartupObject=SpecIISaveTests"
if command -v dotnet >/dev/null; then $RUN "$OUT" -- "$PWD/docs/sample-mod/Longer Sundays"; $RUN "$OUT/specii" $SPECII -- test; else
    podman run --rm -v "$PWD:/src:ro,z" -v gt4-nuget:/root/.nuget -w /src mcr.microsoft.com/dotnet/sdk:10.0 $RUN /tmp/out -- "/src/docs/sample-mod/Longer Sundays"
    podman run --rm -v "$PWD:/src:ro,z" -v gt4-nuget:/root/.nuget -w /src mcr.microsoft.com/dotnet/sdk:10.0 $RUN /tmp/out $SPECII -- test
fi
node tests/launcher/page.mjs "$@"
