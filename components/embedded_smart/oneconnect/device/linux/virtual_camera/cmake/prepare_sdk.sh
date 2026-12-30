#!/usr/bin/env bash
# 把上游 communication_iot_connect 源码树复制到构建目录，并按文件名顺序套用
# device/linux/virtual_camera/patches/ 下的补丁。共享克隆只读，所有改动只发生在副本上，
# 因此摄像头项目可以复用同一组补丁。
#
# 用法：prepare_sdk.sh <上游源码目录> <目标目录> <补丁目录>
set -euo pipefail

SRC="${1:?用法: prepare_sdk.sh <上游目录> <目标目录> <补丁目录>}"
DST="${2:?缺少目标目录}"
PATCH_DIR="${3:?缺少补丁目录}"

if [ ! -f "$SRC/CMakeLists.txt" ] || [ ! -d "$SRC/core" ]; then
    echo "[prepare_sdk] 上游目录不存在或不完整: $SRC" >&2
    exit 1
fi

echo "[prepare_sdk] 复制上游源码 $SRC -> $DST"
rm -rf "$DST"
mkdir -p "$DST"
cp -a "$SRC/." "$DST/"
rm -rf "$DST/.git"

# Windows 上的共享克隆按 CRLF 检出，而上游仓库内容（blob）是 LF；补丁按上游
# 仓库内容生成。这里把副本的文本文件归一化成 LF（只影响 build/ 下的副本），
# 保证补丁既能套在这个 CRLF 工作树的副本上，也能套在 Linux 检出的 LF 树上。
echo "[prepare_sdk] 归一化行尾为 LF"
find "$DST" \( -name '*.c' -o -name '*.h' -o -name '*.txt' -o -name '*.cmake' \
    -o -name '*.gni' -o -name '*.gn' \) -exec sed -i 's/\r$//' {} +

# 按文件名顺序套用补丁；补丁必须一次套上，套不上就立刻失败，避免半套用状态。
# 副本没有 .git，但外层仓库的 .git（Windows 路径，WSL 里打不开）可能被 git
# 向上查找到，用 GIT_CEILING_DIRECTORIES 把仓库发现挡在构建目录之外，
# 让 git apply 以纯文件方式工作。
found=0
for patch in "$PATCH_DIR"/*.patch; do
    [ -e "$patch" ] || break
    found=1
    echo "[prepare_sdk] 应用补丁 $(basename "$patch")"
    (cd "$DST" && GIT_CEILING_DIRECTORIES="$(dirname "$DST")" git apply "$patch")
done
if [ "$found" != 1 ]; then
    echo "[prepare_sdk] $PATCH_DIR 下没有补丁文件" >&2
    exit 1
fi

echo "[prepare_sdk] 完成，SDK 副本已就绪"
