#!/usr/bin/env bash
# Run from the project root. Use clean staging directories.
set -euo pipefail
mkdir -p out/release
case "$1" in
 linux) stage=out/linux; ext=''; build=l; cp -a runtime/linux-x64 "$stage" ;;
 win) stage=out/win; ext=.exe; build=w; unzip -q out/electron-v45.8.1-win32-x64.zip -d "$stage" ;;
 *) exit 2 ;;
esac
mv "$stage/electron$ext" "$stage/Wendao$ext"
app="$stage/resources/app"
mkdir -p "$app/bin"
cp -r ui/{desktop,dist,licenses,package.json} 试玩指南.md "$app/"
cp "out/$build/sim-worker$ext" "$app/bin/"
if [[ $1 == linux ]]; then
 file=out/release/Wendao-0.10.0-Linux-x64.run
 cat packaging/linux.sh > "$file"
 tar -C "$stage" -cf - . | gzip -3 >> "$file"
 chmod +x "$file"
else
 cd out
 (cd win && find . -type f -printf 'Delete "$INSTDIR/%P"\n' && find . -depth -mindepth 1 -type d -printf 'RMDir "$INSTDIR/%P"\n') | tr / '\\' >remove.nsh
 makensis -NOCD ../packaging/windows.nsi
fi
