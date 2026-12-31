#!/bin/sh
# Compile with the installed macOS SDK for this Mac.
set -eu
cd "$(dirname "$0")"
if [ "$(uname -s)" != Darwin ]; then
    printf '%s\n' '请在有 Apple 命令行开发工具的 Mac 上构建。' >&2
    exit 1
fi
cc="$(xcrun --find clang)"
mkdir -p build
dir="$(mktemp -d "$PWD/build/LimeBar.XXXXXX")"
app="$dir/小绿条.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp Info.plist "$app/Contents/"
cp LimeBar.icns "$app/Contents/Resources/"
"$cc" -Os -fobjc-arc -mmacosx-version-min=11.0 -framework Cocoa LimeBar.m -o "$app/Contents/MacOS/LimeBar"
/usr/bin/codesign --sign - "$app"
/usr/bin/codesign --verify --strict --verbose "$app"
printf '完成。应用位于 %s\n' "$app"
