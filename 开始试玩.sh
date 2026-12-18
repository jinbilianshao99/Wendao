#!/usr/bin/env bash
# Offline launcher for an extracted release on a Linux graphical desktop.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
cd "$root/ui"
if [[ "$(uname -s)" != Linux || "$(uname -m)" != x86_64 ]]; then
  printf '%s\n' '本快捷入口适配 Linux x86_64；其他系统请看《试玩指南》。' >&2; exit 2
fi
electron="${WENDAO_ELECTRON:-}"
if [[ -z "$electron" && -f "$root/runtime/linux-x64/electron" ]]; then electron="$root/runtime/linux-x64/electron"; fi
if [[ -z "$electron" && -f "./node_modules/electron/dist/electron" ]]; then electron="$root/ui/node_modules/electron/dist/electron"; fi
if [[ -z "$electron" ]] && command -v electron >/dev/null; then electron="$(command -v electron)"; fi
if [[ -z "$electron" || ! -f "$electron" ]]; then printf '%s\n' '没有找到 Electron。请完整解压试玩包，勿仅解压 ui；也可用 WENDAO_ELECTRON 指定已安装的 Electron。' >&2; exit 2; fi
if [[ "${1:-}" == "--diagnose" ]]; then
  [[ -f ./bin/sim-worker ]] && worker=yes || worker=no
  [[ -x ./bin/sim-worker ]] && workerx=yes || workerx=no
  [[ -x "$electron" ]] && electronx=yes || electronx=no
  [[ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]] && graphics=yes || graphics=no
  printf 'Linux x86_64 · worker文件=%s · worker可执行=%s · Electron可执行=%s · 桌面显示变量=%s\n' "$worker" "$workerx" "$electronx" "$graphics"
  printf '%s\n' '这是静态检查，不会新建旅程、打开或改写存档。请在游戏顶部查看引擎实际连接状态。'
  exit 0
fi
if [[ -z "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]]; then printf '%s\n' '没有检测到图形桌面（DISPLAY/WAYLAND_DISPLAY）；请从 XFCE/其他桌面终端启动。' >&2; exit 2; fi
ensure_exec() {
  [[ -f "$1" ]] || return 1
  [[ -x "$1" ]] || chmod u+x -- "$1" 2>/dev/null || return 1
  [[ -x "$1" ]]
}
if ! ensure_exec "$electron"; then printf '%s\n' 'Electron 不可执行；请将完整试玩包解压至允许执行的个人目录，不要使用 sudo。' >&2; exit 2; fi
handler="$(dirname -- "$electron")/chrome_crashpad_handler"
if [[ -f "$handler" ]] && ! ensure_exec "$handler"; then printf '%s\n' 'Electron 的 crashpad 组件不可执行，请重新完整解压到自己的可执行目录。' >&2; exit 2; fi
if ! ensure_exec ./bin/sim-worker; then printf '%s\n' '引擎文件缺失或不可执行，请完整解压到自己的可执行目录。界面将显示连接状态，现有存档不会被删除。' >&2; fi
exec "$electron" "$root/ui" "$@"
