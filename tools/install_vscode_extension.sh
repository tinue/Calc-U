#!/bin/sh
# Packages a product's VS Code debugger extension as a .vsix and installs
# it into VS Code:
#   tools/install_vscode_extension.sh products/calc-u-1600/vscode/calcu1600-debug
#   tools/install_vscode_extension.sh products/calc-u-1403/vscode/calcu1403-debug
# Re-run after changing the extension, then reload the VS Code window.
# Current VS Code ignores extension folders copied or symlinked into
# ~/.vscode/extensions by hand ("marked as removed"), so installing through
# `code --install-extension` is the way. Packaging needs only python3 (see
# package_vscode_extension.py for why not vsce).
set -e
if [ $# -ne 1 ] || [ ! -f "$1/package.json" ]; then
  echo "usage: $0 <extension folder with a package.json>" >&2
  exit 2
fi
ext=$(cd "$1" && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
vsix="$out/$(basename "$ext").vsix"
python3 "$(dirname "$0")/package_vscode_extension.py" "$ext" "$vsix"
code --install-extension "$vsix" --force
