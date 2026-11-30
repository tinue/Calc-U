#!/usr/bin/env bash
# The Qt app's icons, from tools/gen_icon.py (the only icon source). Run on a
# Mac after changing it; the outputs are committed because the CI runners'
# Xcode cannot compile .icon:
#   frontends/qt6/resources/macos/AppIcon.icon      Icon Composer source (the layer pc1403.svg)
#   frontends/qt6/resources/macos/Assets.car        macOS bundle icon (macOS 26+)
#   frontends/qt6/resources/macos/AppIcon.icns      macOS bundle icon (older macOS)
#   frontends/qt6/resources/linux/calc-u-1403.png   AppImage, window and Web app icon (256 px)
#   frontends/qt6/resources/windows/calc-u-1403.ico exe icon (16-256 px)
# The Linux and Windows icons are the full icon on its rounded square,
# without macOS's margin and shadow (as the other products'). Needs
# rsvg-convert (brew install librsvg), ImageMagick (magick) and Xcode's actool.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
R="$ROOT/frontends/qt6/resources"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

python3 "$ROOT/tools/gen_icon.py" "$TMP/master.svg"

xcrun actool "$R/macos/AppIcon.icon" --compile "$TMP" --app-icon AppIcon --platform macosx \
    --minimum-deployment-target 15.8 --target-device mac --output-partial-info-plist "$TMP/partial.plist" >/dev/null
cp "$TMP/AppIcon.icns" "$TMP/Assets.car" "$R/macos/"

rsvg-convert -w 256 -h 256 "$TMP/master.svg" -o "$R/linux/calc-u-1403.png"
for size in 16 32 48 64 128 256; do
    rsvg-convert -w $size -h $size "$TMP/master.svg" -o "$TMP/ico-$size.png"
done
magick "$TMP"/ico-{16,32,48,64,128,256}.png "$R/windows/calc-u-1403.ico"
echo "icons written to frontends/qt6/resources/{macos,linux,windows}"
