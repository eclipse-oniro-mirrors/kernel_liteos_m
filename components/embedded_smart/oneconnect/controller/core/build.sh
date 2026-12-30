#!/usr/bin/env bash
# 一条命令完成电脑版的配置、编译与测试（在 WSL 里从 controller/core/ 目录执行）：
#   bash build.sh            编译并跑快速回路测试（不含 e2e）
#   bash build.sh --no-test  只编译
#   bash build.sh --e2e      编译 + 顺带构建虚拟摄像头 + 跑全量测试（含发现 e2e）
#   BUILD_DIR=build/pc bash build.sh  指定构建目录
#
# e2e 需要环境变量 VC_SDK_SRC 指向 communication_iot_connect 共享克隆（只读），
# 见 device/linux/virtual_camera/README.md。
set -euo pipefail
export PATH="$HOME/.local/bin:$PATH"
cd "$(dirname "$0")"

BUILD_DIR="${BUILD_DIR:-build/pc}"
BUILD_TYPE="${BUILD_TYPE:-Debug}"

cmake -S . -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE="$BUILD_TYPE"
cmake --build "$BUILD_DIR"

if [ "${1:-}" != "--no-test" ]; then
    if [ "${1:-}" = "--e2e" ]; then
        # 先构建对端（虚拟摄像头）。已配置过就增量构建，不重复复制 SDK 源码树；
        # 改了 device/linux/virtual_camera/patches/ 或上游克隆时，删掉 ../../build/virtual_camera 再跑。
        if [ ! -f "../../build/virtual_camera/CMakeCache.txt" ]; then
            cmake -S ../../device/linux/virtual_camera -B ../../build/virtual_camera -G Ninja
        fi
        cmake --build ../../build/virtual_camera
        ctest --test-dir "$BUILD_DIR" --output-on-failure
    else
        ctest --test-dir "$BUILD_DIR" --output-on-failure -LE e2e
    fi
fi
