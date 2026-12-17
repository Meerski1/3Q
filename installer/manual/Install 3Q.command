#!/bin/bash
# Backup installer for Mac: copies 3Q into your user plugin folders.
# Use this only if 3Q-Installer.pkg won't open. Double-click it (or right-click > Open).
cd "$(dirname "$0")" || exit 1

VST3="$HOME/Library/Audio/Plug-Ins/VST3"
AU="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$VST3" "$AU"

echo "Installing 3Q..."
rm -rf "$VST3/3Q.vst3" "$AU/3Q.component"
cp -R "3Q.vst3" "$VST3/" && echo "  VST3 -> $VST3"
[ -d "3Q.component" ] && cp -R "3Q.component" "$AU/" && echo "  AU   -> $AU"

# Allow macOS to load a plugin that was downloaded from the internet
xattr -dr com.apple.quarantine "$VST3/3Q.vst3" "$AU/3Q.component" 2>/dev/null
killall -9 AudioComponentRegistrar 2>/dev/null

echo ""
echo "Done! In FL Studio: Options > Manage plugins > Find installed plugins."
read -n 1 -s -r -p "Press any key to close..."
