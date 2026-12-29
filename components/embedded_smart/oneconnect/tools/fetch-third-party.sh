#!/bin/bash
# 拉取协议核心和它的测试所依赖的第三方源码（不入库），放在 oneconnect/third_party/ 下。
# 用法（在 WSL 或 Linux 里，从 oneconnect/ 目录执行）：bash tools/fetch-third-party.sh
#
# 版本与官方 OneConnect 组件在 OpenHarmony-5.1.0-Release 分支上编译时所用的保持一致，
# 都是 gitcode.com/openharmony 上的副本。固定到具体提交；上游分支移动时会给出提示。
set -euo pipefail
mkdir -p "$(dirname "$0")/../third_party"
cd "$(dirname "$0")/../third_party"

BRANCH="OpenHarmony-5.1.0-Release"

# 名称  期望的提交前缀（每行一个）
DEPS="mbedtls 47380521aa98
libcoap 991ac004de4b
cJSON d4a35b9f60d5
bounds_checking_function 3d58139f2c4a
googletest f92157de8552"

while read -r name pin; do
    [ -z "$name" ] && continue
    if [ -d "$name/.git" ]; then
        echo "[已有] $name"
        continue
    fi
    echo "[拉取] $name ($BRANCH)"
    git clone --quiet --depth 1 --branch "$BRANCH" \
        "https://gitcode.com/openharmony/third_party_${name}.git" "$name"
    head_commit="$(git -C "$name" rev-parse HEAD)"
    case "$head_commit" in
        "$pin"*) echo "[一致] $name ${head_commit:0:12}" ;;
        *) echo "[注意] $name 当前是 ${head_commit:0:12}，记录的是 ${pin}，上游分支已移动" ;;
    esac
done <<< "$DEPS"
