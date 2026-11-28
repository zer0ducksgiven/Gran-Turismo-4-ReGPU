#!/bin/bash
# One-time setup of a Linux (WSL2 Ubuntu) test bed for gt4pc under Wine.
# Installs Wine (32-bit support), Mesa's Vulkan drivers, then makes a Wine prefix at ~/gt4linux/prefix
# with VKD3D-Proton (D3D12 -> Vulkan) and DXVK's DXGI as native 32-bit DLLs.
# Run as a user with sudo: bash /mnt/d/GT4/tools/wine/setup.sh
set -e
VKD3D=3.1 DXVK=3.2
B=~/gt4linux
mkdir -p "$B"
sudo dpkg --add-architecture i386
sudo apt-get update -qq
sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq wine wine64 wine32:i386 mesa-vulkan-drivers \
    mesa-vulkan-drivers:i386 vulkan-tools winbind zstd
cd "$B"
[ -d vkd3d-proton-$VKD3D ] || { curl -sLO https://github.com/HansKristian-Work/vkd3d-proton/releases/download/v$VKD3D/vkd3d-proton-$VKD3D.tar.zst; tar --zstd -xf vkd3d-proton-$VKD3D.tar.zst; }
[ -d dxvk-$DXVK ] || { curl -sLO https://github.com/doitsujin/dxvk/releases/download/v$DXVK/dxvk-$DXVK.tar.gz; tar -xzf dxvk-$DXVK.tar.gz; }
export WINEPREFIX=$B/prefix WINEDEBUG=-all
[ -d "$WINEPREFIX/drive_c" ] || wineboot -i
SYS=$WINEPREFIX/drive_c/windows/syswow64 # (gt4pc is 32-bit)
cp vkd3d-proton-$VKD3D/x86/d3d12.dll vkd3d-proton-$VKD3D/x86/d3d12core.dll dxvk-$DXVK/x32/dxgi.dll "$SYS/"
for d in d3d12 d3d12core dxgi; do
    wine reg add 'HKCU\Software\Wine\DllOverrides' /v $d /d native /f >/dev/null
done
/usr/lib/wine/wineserver -w || true
echo "gt4pc Wine prefix ready at $WINEPREFIX"
vulkaninfo --summary 2>/dev/null | grep -E "deviceName|driverName"
