#!/bin/bash
# The macOS game folder (run on the Mac): the native gt4pc with the Homebrew libraries it links (SDL3, glslang and
# theirs) copied into lib/ and pointed at there, the fonts and docs the Windows release has, and the launcher as
# "GT4 ReGPU.app" (launcher/GT4Launcher published for osx-arm64, self-contained, so no .NET to install). Everything is
# signed ad hoc: Apple Silicon runs no unsigned code. Not notarised, so a downloaded copy needs its quarantine cleared
# (README-MAC.md says how).
#
#   make_mac.sh OUT GAME LAUNCHER_DIR REPO [VERSION]
#       OUT/GT4-ReGPU-Mac (the folder to play from) and, given VERSION, OUT/GT4-ReGPU-Mac-VERSION.zip.
#       GAME: the linked gt4pc. LAUNCHER_DIR: dotnet publish -r osx-arm64 --self-contained output.
#       REPO: a checkout holding assets/, the docs and tools/macos/README-MAC.md.
#
# The player's files (gt4.ini, memcard, logs, caches) live beside gt4pc, outside the app, so the app's signature
# stays whole and an update can unpack over the folder.
set -euo pipefail
OUT=$1 GAME=$2 LAUNCHER=$3 REPO=$4 VERSION=${5:-}
T="$OUT/GT4-ReGPU-Mac"
APP="$T/GT4 ReGPU.app"
rm -rf "$T"
mkdir -p "$T/lib" "$T/fonts" "$T/courses" "$APP/Contents/MacOS" "$APP/Contents/Resources"

# ---- the game and the libraries it needs from outside the system
cp "$GAME" "$T/gt4pc"
chmod 755 "$T/gt4pc"

# a dependency's real file: absolute, or @rpath/@loader_path resolved against the file that names it
resolve() { # $1 = the file naming it (its original path), $2 = the name
    local from=$1 dep=$2 dir r
    dir=$(dirname "$from")
    case "$dep" in
        @loader_path/*) echo "$dir/${dep#@loader_path/}"; return ;;
        @rpath/*)
            for r in $(otool -l "$from" | awk '/LC_RPATH/ {getline; getline; print $2}'); do
                r=${r/@loader_path/$dir}
                [ -f "$r/${dep#@rpath/}" ] && { echo "$r/${dep#@rpath/}"; return; }
            done
            # Homebrew's own lib folder, the usual answer
            [ -f "/opt/homebrew/lib/${dep#@rpath/}" ] && { echo "/opt/homebrew/lib/${dep#@rpath/}"; return; }
            echo "make_mac: can't find $dep (named by $from)" >&2; exit 1 ;;
        *) echo "$dep" ;;
    esac
}
# the non-system libraries a file names
deps() { otool -L "$1" | tail -n +2 | awk '{print $1}' | grep -v -e '^/usr/lib/' -e '^/System/' || true; }

bundle() { # $1 = a file already in place, $2 = where it came from (for resolving), $3 = how it names lib/
    local file=$1 from=$2 prefix=$3 dep real name
    for dep in $(deps "$file"); do
        [ "$dep" = "$(otool -D "$file" | tail -n +2)" ] && continue # its own id
        real=$(resolve "$from" "$dep")
        name=$(basename "$real")
        install_name_tool -change "$dep" "$prefix/$name" "$file" 2>/dev/null
        # (macOS's bash 3.2 has no maps: a library already in lib/ has been done)
        if [ ! -f "$T/lib/$name" ]; then
            cp -L "$real" "$T/lib/$name"
            chmod 644 "$T/lib/$name"
            install_name_tool -id "@loader_path/$name" "$T/lib/$name" 2>/dev/null
            bundle "$T/lib/$name" "$real" "@loader_path"
        fi
    done
}
bundle "$T/gt4pc" "$GAME" "@executable_path/lib"
for f in "$T"/lib/*.dylib "$T/gt4pc"; do codesign --force -s - "$f" 2>/dev/null; done
echo "libraries: $(ls "$T/lib" | tr '\n' ' ')"
# nothing left pointing outside the folder
if otool -L "$T/gt4pc" "$T"/lib/*.dylib | grep -e /opt/homebrew -e /usr/local; then echo "make_mac: Homebrew paths left" >&2; exit 1; fi

# ---- fonts, the courses' photos, docs, version
cp "$REPO"/assets/fonts/* "$T/fonts/" 2>/dev/null || true
cp "$REPO"/assets/courses/*.png "$T/courses/" # (Championship Builder: src/hal/course_photos.h)
for pair in README.md:README.md LICENSE:LICENSE gt4.ini.example:gt4.ini.example cameras.ini.example:cameras.ini.example \
            docs/MODS.md:MODS.md third_party/silent-cheats/LICENSE:LICENSE-silent-cheats.txt \
            src/hal/gt4r/LICENSE:LICENSE-gt4-revisited.txt third_party/libchdr/NOTICE.txt:LICENSE-libchdr.txt \
            tools/macos/README-MAC.md:README-MAC.md; do
    [ -f "$REPO/${pair%%:*}" ] && cp "$REPO/${pair%%:*}" "$T/${pair##*:}"
done
[ -n "$VERSION" ] && printf '%s' "$VERSION" > "$T/version.txt"

# ---- the launcher app
cp -R "$LAUNCHER"/. "$APP/Contents/MacOS/"
rm -f "$APP/Contents/MacOS/"*.pdb
chmod 755 "$APP/Contents/MacOS/GT4Launcher"
ICONSET=$(mktemp -d)/gt4.iconset
mkdir -p "$ICONSET"
for s in 16 32 128 256 512; do
    sips -z $s $s "$REPO/assets/icon.png" --out "$ICONSET/icon_${s}x${s}.png" >/dev/null
    sips -z $((s * 2)) $((s * 2)) "$REPO/assets/icon.png" --out "$ICONSET/icon_${s}x${s}@2x.png" >/dev/null
done
iconutil -c icns "$ICONSET" -o "$APP/Contents/Resources/gt4.icns"
cat > "$APP/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>GT4 ReGPU</string>
    <key>CFBundleDisplayName</key><string>Gran Turismo 4 ReGPU</string>
    <key>CFBundleIdentifier</key><string>io.github.gt4regpu.launcher</string>
    <key>CFBundleExecutable</key><string>GT4Launcher</string>
    <key>CFBundleIconFile</key><string>gt4</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>${VERSION:-0.0.0}</string>
    <key>CFBundleVersion</key><string>${VERSION:-0.0.0}</string>
    <key>LSMinimumSystemVersion</key><string>13.0</string>
    <key>LSApplicationCategoryType</key><string>public.app-category.racing-games</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
EOF
codesign --force --deep -s - "$APP" 2>/dev/null
codesign --verify --deep "$APP" && echo "app: signed (ad hoc)"

if [ -n "$VERSION" ]; then
    ZIP="$OUT/GT4-ReGPU-Mac-$VERSION.zip"
    rm -f "$ZIP"
    (cd "$OUT" && ditto -c -k --keepParent GT4-ReGPU-Mac "$ZIP")
    echo "$ZIP: $(du -h "$ZIP" | cut -f1)"
fi
echo "$T: $(du -sh "$T" | cut -f1)"
