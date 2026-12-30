#!/usr/bin/env bash
# Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
#
# Redistribution and use in source and binary forms, with or without modification,
# are permitted provided that the following conditions are met:
#
# 1. Redistributions of source code must retain the above copyright notice, this list of
# conditions and the following disclaimer.
#
# 2. Redistributions in binary form must reproduce the above copyright notice, this list
# of conditions and the following disclaimer in the documentation and/or other materials
# provided with the distribution.
#
# 3. Neither the name of the copyright holder nor the names of its contributors may be used
# to endorse or promote products derived from this software without specific prior written
# permission.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
# "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
# THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
# PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
# CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
# EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
# PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
# OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
# WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
# OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
# ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
# build_host.sh - build of the mcs host tools
# Artifacts: host_server and mcs_cmd (to /data on the board)
# Toolchain: OH clang with a musl sysroot (override with the MUSL environment variable)
# libmica: master-code staging (override with RK3568_MASTER_ROOT)
set -eu
HOST_SRC=$(cd "$(dirname "$0")" && pwd)
MASTER=${RK3568_MASTER_ROOT:-/home/t30028416/test/MAINTEST/master-code}
CODE=$MASTER
MUSL=${MUSL:-/home/t30028416/test_tools/rk3568_host_deps/musl_sysroot}
OUT=${OUT:-$HOST_SRC/out}
SOC=$CODE/device/soc/rockchip/rk3568/mcs
LLVMBIN=$CODE/prebuilts/clang/ohos/linux-x86_64/llvm/bin

INC="-I$SOC/libmica/include -I$SOC/prebuilt/include -I$HOST_SRC/.."
LIB="-L$SOC/out/staging/lib -L$SOC/prebuilt/lib"
TFLAGS="--target=aarch64-linux-ohos --sysroot=$MUSL -I$MUSL/include/aarch64-linux-ohos -B$MUSL/lib/aarch64-linux-ohos -L$MUSL/lib/aarch64-linux-ohos"
LDFLAGS="-Wl,--dynamic-linker=/data/lib/ld-musl-aarch64.so.1"

mkdir -p $OUT
echo "[build_host] host_server ..."
$LLVMBIN/clang $TFLAGS $INC -O2 -Wall -Wno-unused-parameter \
    $LDFLAGS -o $OUT/host_server \
    $HOST_SRC/host_server.c $HOST_SRC/host_slave.c $HOST_SRC/host_passive.c \
    $LIB -lmica -l:libmetal.so.1 -l:libopen_amp.so.1 -lmica_compat -lpthread

echo "[build_host] mcs_cmd ..."
$LLVMBIN/clang $TFLAGS -O2 -Wall -static -o $OUT/mcs_cmd $HOST_SRC/mcs_cmd.c

echo BUILD_OK
$LLVMBIN/llvm-readelf -h $OUT/host_server | grep -E "Class:|Machine:"
