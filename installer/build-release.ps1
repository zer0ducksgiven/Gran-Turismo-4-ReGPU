# Builds a release from the current build into installer\dist:
#   GT4-ReGPU-Setup-<name>.exe  the installer (first installs)
#   GT4-ReGPU-Portable-<version>.zip  the same files to unpack anywhere and play, nothing to install
#   GT4-<version>-patch.zip     the update the launcher's Updates tab downloads and unpacks over an install
#   GT4-ReGPU-Linux-<version>.tar.gz  the same game for Linux (Proton), with the launcher built for Linux (tools/make_linux.py)
#   SHA256SUMS.txt
# and adds GT4-ReGPU-Mac-<version>.zip to the sums when tools/macos/release_mac.sh has put it there (run that first)
# Usage: installer\build-release.ps1 [-Name 0.1.0-beta]
# gt4pc.exe is the 64-bit game (build64.cmd). Releases up to 0.9.9 had the 32-bit one and Spec II's old game too.
# The version is gt4pc.exe's (project(gt4pc VERSION ...) in CMakeLists.txt): raise it there for each release, rebuild,
# then run this. The launcher updates when a release's version is newer than the installed gt4pc.exe's.
# Nothing from the game goes in: the port's own files only (the installer asks for the user's disc image).
param([string]$Name = "")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root "build\Release\gt4pc.exe"
if (-not (Test-Path $exe)) { throw "No build\Release\gt4pc.exe: build it first (build64.cmd Release)." }
$Version = (Get-Item $exe).VersionInfo.ProductVersion.Trim()
if (-not $Name) { $Name = $Version }
if (-not $Name.StartsWith($Version)) { throw "-Name $Name doesn't start with gt4pc.exe's version $Version." }
function Get-Machine($file) { $b = [IO.File]::ReadAllBytes($file); [BitConverter]::ToUInt16($b, [BitConverter]::ToInt32($b, 0x3C) + 4) }
if ((Get-Machine $exe) -ne 0x8664) { throw "build\Release\gt4pc.exe is not the 64-bit game: build it with build64.cmd." }
$xr = Join-Path $root "third_party\openxr\bin64\openxr_loader.dll" # VR
if (-not (Test-Path $xr)) { throw "No 64-bit OpenXR loader ($xr)." }

$payload = Join-Path $PSScriptRoot "payload"
$dist = Join-Path $PSScriptRoot "dist"
Remove-Item -Recurse -Force $payload -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force "$payload\fonts", "$payload\courses", "$payload\docs", $dist | Out-Null

Copy-Item $exe $payload
Copy-Item $xr "$payload\openxr_loader.dll"
Copy-Item "$root\assets\fonts\*" "$payload\fonts" -Recurse
Copy-Item "$root\assets\courses\*.png" "$payload\courses" # the Championship Builder's photos of the courses
Copy-Item "$root\README.md", "$root\LICENSE", "$root\gt4.ini.example", "$root\cameras.ini.example", "$root\docs\MODS.md", "$root\event.ini.example", "$root\patch.ini.example", "$root\paint.ini.example" "$payload\docs"
Copy-Item "$root\docs\sample-mod" "$payload\docs" -Recurse # docs/MODS.md, "Switches and options"
Copy-Item "$root\third_party\silent-cheats\LICENSE" "$payload\docs\LICENSE-silent-cheats.txt" # the GT3 style camera (MIT: the notice goes along)
Copy-Item "$root\src\hal\gt4r\LICENSE" "$payload\docs\LICENSE-gt4-revisited.txt" # mods that add cars (MIT: the notice goes along)
Copy-Item "$root\third_party\libchdr\NOTICE.txt" "$payload\docs\LICENSE-libchdr.txt" # CHD images (BSD: the notice goes along)
Copy-Item "$root\third_party\firing-order\LICENSE" "$payload\docs\LICENSE-firing-order.txt" # the simulated engine sound (MIT: the notice goes along)
Copy-Item "$root\third_party\openxr\LICENSE" "$payload\docs\LICENSE-openxr.txt" # the OpenXR loader (Apache 2.0: the licence goes along)

# The launcher, self-contained (no .NET to install). A framework-dependent publish beside it says which of its files are
# the launcher's own: only those go in the patch (the .NET runtime files stay as the installer put them).
$proj = "$root\launcher\GT4Launcher\GT4Launcher.csproj"
dotnet publish $proj -c Release -o "$payload\launcher" -p:SelfContained=true "-p:Version=$Version" --nologo -v q
if ($LASTEXITCODE -ne 0) { throw "dotnet publish (self-contained) failed with $LASTEXITCODE" }
$fd = Join-Path $env:TEMP "gt4-launcher-fd"
Remove-Item -Recurse -Force $fd -ErrorAction SilentlyContinue
dotnet publish $proj -c Release -o $fd -p:SelfContained=false "-p:Version=$Version" --nologo -v q
if ($LASTEXITCODE -ne 0) { throw "dotnet publish (framework-dependent) failed with $LASTEXITCODE" }
Get-ChildItem "$payload\launcher" -Recurse -Filter *.pdb | Remove-Item
$own = Get-ChildItem $fd -Recurse -File | Where-Object Extension -ne ".pdb" | ForEach-Object { $_.FullName.Substring($fd.Length + 1) }
Remove-Item -Recurse -Force $fd

# The installer
$iscc = "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
& $iscc /Q "/DAppVersion=$Version" "/DAppVersionName=$Name" (Join-Path $PSScriptRoot "gt4.iss")
if ($LASTEXITCODE -ne 0) { throw "ISCC failed with $LASTEXITCODE" }
$setup = Join-Path $dist "GT4-ReGPU-Setup-$Name.exe"

# The portable zip: what the installer installs, in one folder
$portable = Join-Path $dist "GT4-ReGPU-Portable-$Version.zip"
Remove-Item $portable -ErrorAction SilentlyContinue
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$zip = [System.IO.Compression.ZipFile]::Open($portable, "Create")
try {
    foreach ($from in $payload, "$payload\docs") {
        Get-ChildItem $from -Recurse -File | Where-Object { $from -ne $payload -or -not $_.FullName.StartsWith("$payload\docs\") } | ForEach-Object {
            $entry = "GT4-ReGPU/" + $_.FullName.Substring($from.Length + 1).Replace('\', '/')
            [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $_.FullName, $entry, "Optimal")
        }
    }
}
finally { $zip.Dispose() }

# The patch: paths relative to the install folder (Updater.Apply unpacks it there)
$patch = Join-Path $dist "GT4-$Version-patch.zip"
Remove-Item $patch -ErrorAction SilentlyContinue
$zip = [System.IO.Compression.ZipFile]::Open($patch, "Create")
try {
    $add = { param($file, $entry) [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $file, $entry.Replace('\', '/'), "Optimal") }
    & $add "$payload\gt4pc.exe" "gt4pc.exe"
    & $add "$payload\openxr_loader.dll" "openxr_loader.dll"
    Get-ChildItem "$payload\fonts" -File | ForEach-Object { & $add $_.FullName "fonts/$($_.Name)" }
    Get-ChildItem "$payload\courses" -File | ForEach-Object { & $add $_.FullName "courses/$($_.Name)" }
    Get-ChildItem "$payload\docs" -File | ForEach-Object { & $add $_.FullName $_.Name }
    foreach ($rel in $own) {
        $file = Join-Path "$payload\launcher" $rel
        if (Test-Path $file) { & $add $file "launcher/$rel" }
    }
}
finally { $zip.Dispose() }

# Linux: the 64-bit game from the payload, the launcher published for linux-x64, play.sh (tools/make_linux.py)
$linux = Join-Path $dist "GT4-ReGPU-Linux-$Version.tar.gz"
& py -3 (Join-Path $root "tools\make_linux.py") $Version
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $linux)) { throw "The Linux package failed (tools\make_linux.py)." }

# The Mac: built on a Mac from the same commit (tools/macos/release_mac.sh). Its launchers offer a release only when it has one
$assets = @($setup, $portable, $patch, $linux)
$mac = Join-Path $dist "GT4-ReGPU-Mac-$Version.zip"
if (Test-Path $mac) { $assets += $mac } else { Write-Warning "No $(Split-Path $mac -Leaf) in installer\dist: Mac players get no update from this release (tools/macos/release_mac.sh)." }
$sums = foreach ($f in $assets) { "{0}  {1}" -f (Get-FileHash $f -Algorithm SHA256).Hash.ToLower(), (Split-Path $f -Leaf) }
Set-Content -Path (Join-Path $dist "SHA256SUMS.txt") -Value $sums -Encoding ascii
Write-Host "Built $Name (version $Version):"
Get-ChildItem $assets | ForEach-Object { Write-Host ("  {0}  {1:N1} MB" -f $_.Name, ($_.Length / 1MB)) }
