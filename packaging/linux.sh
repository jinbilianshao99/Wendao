#!/usr/bin/env bash
set -euo pipefail
[[ $(uname -sm) == 'Linux x86_64' ]] || exit 1
base="$HOME/.local/share"
dest="$base/Wendao-0.10.0"
mkdir -p "$base/applications"
tmp=$(mktemp -d "$base/.wendao.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
tail -n +"$(awk '/^__DATA__$/{print NR+1;exit}' "$0")" "$0" | tar xzf - -C "$tmp"
mv -T "$tmp" "$dest" || { echo "请先移走已有目录 $dest"; exit 1; }
cat > "$base/applications/wendao.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=问道苍生
Exec="$dest/Wendao"
Icon=applications-games
Categories=Game;
Terminal=false
DESKTOP
echo "安装完成。请从应用菜单打开问道苍生，或运行 $dest/Wendao"
exit 0
__DATA__
