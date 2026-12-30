#!/bin/bash
# 上板联调时电脑一侧的对端（在 WSL 里跑）：发现与控制桥 + 虚拟摄像头。
# 与 Windows 上的 lan_relay.py 配合使用，步骤见 ../README.md 第七节。
#
#   bash device/linux/virtual_camera/tools/onboard-peer.sh [虚拟摄像头的参数…]
#
# 虚拟摄像头的 stdin 接一个命名管道，方便在联调中触发「有人经过」：
#   echo person > /tmp/oneconnect-onboard.in
# 数据目录在 build/onboard-peer/data（重启虚拟摄像头后配对状态保留；要回到未配对状态
# 就删掉这个目录再启动）。按 Ctrl+C 或结束本脚本会一并停掉虚拟摄像头。
# 前置：在 controller/core/ 目录执行过 bash build.sh --e2e（或按 README 第二节构建过虚拟摄像头）。
set -u
# 本脚本在组件的 device/linux/virtual_camera/tools/ 下，向上四层是 oneconnect/ 目录
ONECONNECT_ROOT="$(cd "$(dirname "$0")/../../../.." && pwd)"
VC="$ONECONNECT_ROOT/build/virtual_camera/virtual_camera"
BRIDGE="$ONECONNECT_ROOT/device/linux/virtual_camera/tools/vc_bridge.py"
DATA_DIR="$ONECONNECT_ROOT/build/onboard-peer/data"
# 命名管道放在 /tmp：D 盘的挂载不支持命名管道
FIFO=/tmp/oneconnect-onboard.in

[ -x "$VC" ] || { echo "没有找到虚拟摄像头 $VC，先按 device/linux/virtual_camera/README.md 第二节构建" >&2; exit 1; }
mkdir -p "$DATA_DIR"
[ -p "$FIFO" ] || mkfifo "$FIFO"

python3 "$BRIDGE" --verbose &
BRIDGE_PID=$!
# 把管道以读写方式打开：这样读端不会因为还没有人写入而看到文件结束
exec 3<> "$FIFO"
"$VC" --data-dir "$DATA_DIR" "$@" <&3 &
VC_PID=$!
echo "==> 发现与控制桥已启动（PID $BRIDGE_PID），虚拟摄像头已启动（PID $VC_PID，数据目录 $DATA_DIR）"
echo "==> 触发「有人经过」：echo person > $FIFO"

cleanup() {
  kill "$VC_PID" 2>/dev/null
  kill "$BRIDGE_PID" 2>/dev/null
  wait 2>/dev/null
  echo "==> 对端已停止"
}
trap cleanup EXIT INT TERM
# 只等虚拟摄像头：它退出（例如被移除后模拟重启）时本脚本随之结束并停掉桥；
# 桥不会自己退出，等它的话清理就永远轮不到。
wait "$VC_PID"
