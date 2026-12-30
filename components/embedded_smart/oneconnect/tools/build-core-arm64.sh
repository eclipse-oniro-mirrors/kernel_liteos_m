#!/bin/bash
# 协议核心的 arm64 构建（OpenHarmony native SDK），产物是 liboneconnect_core.so。用到它的应用把
# 这个库随自己的安装包打包，并在构建时指出它放在哪里。协议核心的源码有改动后要重新执行。
#
# 在 Windows 上用 Git Bash，从 oneconnect/ 目录执行：
#   bash tools/build-core-arm64.sh                只构建，库留在 controller/core/build/ohos-arm64/
#   bash tools/build-core-arm64.sh <输出目录>      构建后把库复制到 <输出目录>
# 用到的 OpenHarmony SDK 默认按 Windows 上的标准安装位置查找（%LOCALAPPDATA%\OpenHarmony\Sdk 下的 23，
# 即 DevEco Studio 下载 SDK 的位置），安装位置不同时用环境变量 OHOS_SDK_HOME 指定 SDK 根目录
# （其下有名为 23 的子目录）。
set -euo pipefail
if [ "$#" -gt 1 ]; then
    echo "用法：bash tools/build-core-arm64.sh [输出目录]" >&2
    exit 2
fi
cd "$(dirname "$0")/.."

if [ ! -f third_party/libcoap/include/coap3/coap.h ]; then
    echo "缺少第三方源码：先执行 bash tools/fetch-third-party.sh" >&2
    exit 1
fi
# 协议核心的构建配置（controller/core/cmake/ohos-arm64-init.cmake）从环境变量 OHOS_SDK_HOME 读取 SDK 的位置，
# 这里按 Windows 写法给出默认值（标准安装位置），cmake 要按这个写法才能找到文件。
export OHOS_SDK_HOME="${OHOS_SDK_HOME:-C:/Users/$USERNAME/AppData/Local/OpenHarmony/Sdk}"
if [ ! -d "$OHOS_SDK_HOME/23/native" ]; then
    echo "找不到 OpenHarmony SDK：$OHOS_SDK_HOME/23/native" >&2
    echo "SDK 在别的位置时，用环境变量 OHOS_SDK_HOME 指定 SDK 根目录（其下有名为 23 的子目录）" >&2
    exit 1
fi

SDK="$OHOS_SDK_HOME/23/native"
CMAKE="$SDK/build-tools/cmake/bin/cmake.exe"
# cygpath：Git Bash 的 MSYS 工具不认 "C:/..." 形式的 PATH 项（cmake.exe 因此找不到 ninja）；
# 转成 /c/... 后，原生程序收到的仍然是可以用的 Windows 路径。
if command -v cygpath >/dev/null 2>&1; then
    export PATH="$(cygpath "$SDK/build-tools/cmake/bin"):$PATH"
else
    export PATH="$SDK/build-tools/cmake/bin:$PATH"
fi

"$CMAKE" -S controller/core -B controller/core/build/ohos-arm64 -G Ninja -C controller/core/cmake/ohos-arm64-init.cmake
"$CMAKE" --build controller/core/build/ohos-arm64

BUILT="controller/core/build/ohos-arm64/liboneconnect_core.so"
if [ "$#" -eq 1 ]; then
    mkdir -p "$1"
    cp "$BUILT" "$1/"
    echo "==> $(cd "$1" && pwd)/liboneconnect_core.so 就位"
else
    echo "==> $(pwd)/$BUILT"
fi
