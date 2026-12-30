#!/usr/bin/env bash
# 一条命令完成虚拟摄像头的自检（发现链路、取图接口）：
#   构建 → 启动一个实例 → 发送官方发现请求 → 校验应答字段 → 校验取图接口 → 停止实例。
# 取图接口的约定见 docs/contracts/snapshot-image.md。
#
# 用法（在 WSL 里执行，在哪个目录执行都可以）：
#   bash device/linux/virtual_camera/tools/check_discovery.sh
# 可用环境变量：
#   BUILD_DIR   构建目录，相对于 oneconnect/ 目录（默认 build/virtual_camera）
#   SN / PROD_ID  自检实例使用的序列号与产品标识（默认值见下）
set -euo pipefail
export PATH="$HOME/.local/bin:$PATH"

# 本脚本在组件的 device/linux/virtual_camera/tools/ 下，向上四层是 oneconnect/ 目录
WORKTREE_ROOT="$(cd "$(dirname "$0")/../../../.." && pwd)"
cd "$WORKTREE_ROOT"

BUILD_DIR="${BUILD_DIR:-build/virtual_camera}"
SN="${SN:-VC-2026-000001}"
PROD_ID="${PROD_ID:-00414}"
BIN="$BUILD_DIR/virtual_camera"
LOG="$(mktemp -t vc-check-log.XXXXXX)"

echo "[check] 1/6 配置并构建（目录 $BUILD_DIR）"
cmake -S device/linux/virtual_camera -B "$BUILD_DIR" -G Ninja
cmake --build "$BUILD_DIR"

echo "[check] 2/6 启动虚拟摄像头实例 sn=$SN prodId=$PROD_ID"
DATA_PARENT="$(mktemp -d -t vc-check-data.XXXXXX)"
"$BIN" --sn "$SN" --prod-id "$PROD_ID" --data-dir "$DATA_PARENT/iotc" >"$LOG" 2>&1 &
VC_PID=$!
cleanup() {
    kill "$VC_PID" 2>/dev/null || true
    wait "$VC_PID" 2>/dev/null || true
}
trap cleanup EXIT

echo "[check] 3/6 等待设备侧发现服务就绪"
up=0
for _ in $(seq 1 40); do
    if ! kill -0 "$VC_PID" 2>/dev/null; then
        echo "[check] 虚拟摄像头进程提前退出，日志如下："
        cat "$LOG"
        exit 1
    fi
    if python3 device/linux/virtual_camera/tools/discover.py --timeout 1 --quiet; then
        up=1
        break
    fi
    sleep 0.3
done
if [ "$up" != 1 ]; then
    echo "[check] 等待超时，未收到发现应答。虚拟摄像头日志如下："
    cat "$LOG"
    exit 1
fi

echo "[check] 4/6 发送官方发现请求并校验应答字段"
set +e
python3 device/linux/virtual_camera/tools/discover.py --timeout 3 --expect-sn "$SN" --expect-prod-id "$PROD_ID"
CHECK_RC=$?
set -e

echo "[check] 5/6 校验取图接口"
set +e
python3 device/linux/virtual_camera/tools/check_snapshot.py
SNAPSHOT_RC=$?
set -e

echo "[check] 6/6 停止虚拟摄像头实例"
cleanup
trap - EXIT

if [ "$CHECK_RC" -ne 0 ] || [ "$SNAPSHOT_RC" -ne 0 ]; then
    echo "[check] 自检失败"
    exit 1
fi
echo "[check] 自检通过：虚拟摄像头应答了官方发现请求，应答字段与配置一致；取图接口符合约定"
