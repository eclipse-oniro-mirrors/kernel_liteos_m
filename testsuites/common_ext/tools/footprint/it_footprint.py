#!/usr/bin/env python3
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
"""footprint 模块套件入口 (ICUNIT It_los_task.c 套件注册的 python 镜像).

结构对齐 it_los_atomic_001.c + It_los_task.c:
  - it_footprint_nnn.py 内 it_footprint_nnn() 仅做 test_add_case 自注册
  - 本入口依序调用注册函数, 再由 icunit_run 统一执行并输出板端同款日志
前置:  artifacts/qemu_baseline (板级阶段归档) + fx/ 夹具 (gen_inputs.py 再生成),
       缺失时套件整体 SKIP, 不计 FAIL。
用法:  python3 it_footprint.py [用例名...]   (默认全部)
"""
import sys

from os_test import icunit_run, log, have_replay_inputs
from it_footprint_001 import it_footprint_001
from it_footprint_002 import it_footprint_002
from it_footprint_003 import it_footprint_003
from it_footprint_004 import it_footprint_004
from it_footprint_005 import it_footprint_005
from it_footprint_006 import it_footprint_006
from it_footprint_007 import it_footprint_007
from it_footprint_008 import it_footprint_008
from it_footprint_009 import it_footprint_009
from it_footprint_010 import it_footprint_010
from it_footprint_011 import it_footprint_011
from it_footprint_012 import it_footprint_012
from it_footprint_013 import it_footprint_013
from it_footprint_014 import it_footprint_014
from it_footprint_015 import it_footprint_015
from it_footprint_016 import it_footprint_016
from it_footprint_017 import it_footprint_017
from it_footprint_021 import it_footprint_021
from it_footprint_022 import it_footprint_022
from it_footprint_023 import it_footprint_023

it_footprint_001()   # test_add_case 自注册 (镜像 It_los_task.c 中 ItLosXxx() 注册调用)
it_footprint_002()
it_footprint_003()
it_footprint_004()
it_footprint_005()
it_footprint_006()
it_footprint_007()
it_footprint_008()
it_footprint_009()
it_footprint_010()
it_footprint_011()
it_footprint_012()
it_footprint_013()
it_footprint_014()
it_footprint_015()
it_footprint_016()
it_footprint_017()
it_footprint_021()
it_footprint_022()
it_footprint_023()


def it_suite_footprint(only=None):
    if not have_replay_inputs():
        log("[it_suite_footprint] SKIP (缺板级阶段产物 qemu_baseline 或 fx 夹具: "
            "先执行板级阶段构建归档并运行 gen_inputs.py 再回放)")
        return 0
    return icunit_run(only)

if __name__ == "__main__":
    sys.exit(1 if it_suite_footprint(sys.argv[1:] or None) else 0)
