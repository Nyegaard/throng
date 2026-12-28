#!/bin/sh
# Puts Throng where music programs look for it, for this user only. macOS blocks what was downloaded and isn't signed with an Apple developer account:
# xattr takes that "downloaded" mark off these files, and off nothing else. No password needed
set -e
cd "$(dirname "$0")"
if [ "$(uname -m)" != arm64 ]; then echo "Throng needs a Mac with an Apple chip (M1 or later). This one has an Intel processor, so nothing was installed."; exit 1; fi
P="$HOME/Library/Audio/Plug-Ins"; mkdir -p "$P/VST3" "$P/Components"
put() { rm -rf "$2/$1"; cp -R "$1" "$2/"; xattr -dr com.apple.quarantine "$2/$1" 2>/dev/null || true; echo "  $2/$1"; }
echo "Installed:"
put Throng.vst3 "$P/VST3"
put Throng.component "$P/Components"
xattr -dr com.apple.quarantine Throng.app 2>/dev/null || true
# macOS keeps a list of Audio Units and doesn't notice a new one until this small helper has started again, which it does by itself
killall AudioComponentRegistrar 2>/dev/null || true
sleep 3
echo; echo "Throng.app in this folder plays by itself: it can be opened now."
echo "In your music program, look for new plugins, or start it again."
