#!/bin/bash
# 在 WSL 或 Linux 里构建并运行设备管理的电脑版测试（从本目录执行）：
#   bash build.sh            单元测试（秒级）
#   bash build.sh --e2e      另跑端到端：设备管理对真实的虚拟摄像头进程（分钟级）
# 前提：在 oneconnect/ 目录下执行过 tools/fetch-third-party.sh；
# 端到端还需要虚拟摄像头，由 core/build.sh --e2e 构建（做法见 core/README.md）。
set -euo pipefail
# cmake 和 ninja 可能装在用户目录下（~/.local/bin），非登录 shell 的 PATH 里没有这个目录
export PATH="$HOME/.local/bin:$PATH"
cd "$(dirname "$0")"

BUILD_DIR="${BUILD_DIR:-build}"
cmake -S . -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build "$BUILD_DIR"
if [ "${1:-}" = "--e2e" ]; then
    ctest --test-dir "$BUILD_DIR" --output-on-failure
else
    ctest --test-dir "$BUILD_DIR" --output-on-failure -LE e2e
fi
