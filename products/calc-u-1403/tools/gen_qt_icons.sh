#!/usr/bin/env bash
# The Qt app's icons. A placeholder until the real icon is drawn: a square
# crop of the PC-1403H faceplate (the display and the keys below it, from
# frontends/qt6/resources/faceplates/pc1403h.png). Run on a Mac after
# changing the crop; the outputs are committed because the CI runners' Xcode
# cannot compile .icon:
#   frontends/qt6/resources/macos/AppIcon.icon      Icon Composer source (the crop as its layer)
#   frontends/qt6/resources/macos/Assets.car        macOS bundle icon (macOS 26+)
#   frontends/qt6/resources/macos/AppIcon.icns      macOS bundle icon (older macOS)
#   frontends/qt6/resources/linux/calc-u-1403.png   AppImage icon and window icon (256 px)
#   frontends/qt6/resources/windows/calc-u-1403.ico exe icon (16-256 px)
# The Linux and Windows icons are the crop on the full rounded square,
# without macOS's margin and shadow (as the other products'). Needs
# ImageMagick (magick) and Xcode's actool.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
R="$ROOT/frontends/qt6/resources"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

# The crop in the art's own units (2576 x 1150): x 258, y 26, 1107 square.
magick "$R/faceplates/pc1403h.png" -crop 1107x1107+258+26 +repage -resize 1024x1024 "$TMP/crop.png"

ICON="$R/macos/AppIcon.icon"
mkdir -p "$ICON/Assets"
cp "$TMP/crop.png" "$ICON/Assets/pc1403h.png"
cat > "$ICON/icon.json" <<'JSON'
{
  "fill" : {
    "solid" : "display-p3:0.17253,0.15300,0.12548,1.00000"
  },
  "groups" : [
    {
      "layers" : [
        {
          "glass" : false,
          "image-name" : "pc1403h.png",
          "name" : "pc1403h"
        }
      ],
      "shadow" : {
        "kind" : "neutral",
        "opacity" : 0.5
      },
      "translucency" : {
        "enabled" : false,
        "value" : 0.5
      }
    }
  ],
  "supported-platforms" : {
    "squares" : "shared"
  }
}
JSON
xcrun actool "$ICON" --compile "$TMP" --app-icon AppIcon --platform macosx \
    --minimum-deployment-target 15.8 --target-device mac --output-partial-info-plist "$TMP/partial.plist" >/dev/null
cp "$TMP/AppIcon.icns" "$TMP/Assets.car" "$R/macos/"

# Flat icon: the crop on a rounded square.
magick -size 1024x1024 xc:none -fill white -draw "roundrectangle 0,0 1023,1023 185,185" "$TMP/mask.png"
magick "$TMP/crop.png" "$TMP/mask.png" -alpha off -compose CopyOpacity -composite "$TMP/flat.png"
magick "$TMP/flat.png" -resize 256x256 "$R/linux/calc-u-1403.png"
magick "$TMP/flat.png" -define icon:auto-resize=256,128,64,48,32,16 "$R/windows/calc-u-1403.ico"
echo "icons written to frontends/qt6/resources/{macos,linux,windows}"
