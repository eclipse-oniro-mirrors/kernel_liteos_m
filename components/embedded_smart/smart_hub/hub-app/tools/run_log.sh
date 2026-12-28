#!/bin/bash
# 启动应用（可选先强制停止），等待一段时间，然后输出应用自己打印的日志。
# 用法：tools/run_log.sh [等待秒数，默认 30]
#       RESTART=1 tools/run_log.sh   先强制停止应用再启动，得到一次干净的启动
#
# 在 Git Bash 中运行。hdc 由下面的环境变量定位，不设置时取默认值（为了不必每次输入，可以写进 ~/.bashrc）：
#   HDC         hdc 可执行文件（默认依次找：PATH 里的 hdc、SDK 的 toolchains 目录下的 hdc）
#   SDK_DIR     OpenHarmony SDK 根目录，其下有以版本号命名的子目录（默认 %LOCALAPPDATA%\OpenHarmony\Sdk，
#               即 DevEco Studio 下载 SDK 的位置）
#   SDK_VERSION 上述子目录的名字（默认 23）
#   HDC_TARGET  设备连接键（hdc list targets 列出的那一列）
set -euo pipefail

BUNDLE_NAME=com.aihome.hub
ABILITY_NAME=EntryAbility
WAIT_SECONDS="${1:-30}"
SDK_VERSION="${SDK_VERSION:-23}"
SDK_DIR="${SDK_DIR:-/c/Users/$USERNAME/AppData/Local/OpenHarmony/Sdk}"
# hdc 随 SDK 安装在 toolchains 目录下；它既不在 PATH 里也不在这个目录时，用环境变量 HDC 指定
HDC="${HDC:-$(command -v hdc || echo "$SDK_DIR/$SDK_VERSION/toolchains/hdc.exe")}"
if [ ! -x "$HDC" ] && ! command -v "$HDC" >/dev/null 2>&1; then
  echo "找不到 hdc：$HDC" >&2
  echo "用环境变量 HDC 指定 hdc 可执行文件（在 SDK 的 toolchains 目录下），或者把它所在的目录加入 PATH" >&2
  exit 1
fi
HDC_ARGS=()
if [ -n "${HDC_TARGET:-}" ]; then
  HDC_ARGS=(-t "$HDC_TARGET")
fi
# 设备上的路径不能被 Git Bash 改写
board() {
  MSYS_NO_PATHCONV=1 "$HDC" ${HDC_ARGS[@]+"${HDC_ARGS[@]}"} shell "$@"
}

if [ "${RESTART:-0}" = "1" ]; then
  board "aa force-stop $BUNDLE_NAME"
fi
board "hilog -r" >/dev/null
board "aa start -b $BUNDLE_NAME -a $ABILITY_NAME"
echo "已启动应用，等待 ${WAIT_SECONDS} 秒…"
sleep "$WAIT_SECONDS"
# 应用自己的日志都带应用编号 A01201；进程号列表用于区分应用进程和它启动的 Agent 进程
board "hilog -x" | grep -a 'A01201/' | cut -c1-400
echo "--- 相关进程"
board "ps -ef | grep -E '$BUNDLE_NAME|rt/node|ld-linux-aarch64' | grep -v grep" || true
