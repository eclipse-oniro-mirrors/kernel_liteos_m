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
"""stackusage 模块套件入口 (ICUNIT It_los_task.c 套件注册的 python 镜像).

结构对齐 it_los_atomic_001.c + It_los_task.c:
  - it_stackusage_nnn.py 内 it_stackusage_nnn() 仅做 test_add_case 自注册
  - 本入口依序调用注册函数, 再由 icunit_run 统一执行并输出板端同款日志
前置(真实镜像类用例):  artifacts/qemu_baseline + artifacts/ws63_baseline
       (板级阶段归档); 合成样本随仓 fx/。缺失时用例记 [Skipped], 不计 FAIL。
用法:  python3 it_stackusage.py [用例名...]   (默认全部)
"""
import sys

from os_test import icunit_run
from it_stackusage_001 import it_stackusage_001
from it_stackusage_002 import it_stackusage_002
from it_stackusage_003 import it_stackusage_003
from it_stackusage_004 import it_stackusage_004
from it_stackusage_005 import it_stackusage_005
from it_stackusage_006 import it_stackusage_006
from it_stackusage_007 import it_stackusage_007
from it_stackusage_008 import it_stackusage_008
from it_stackusage_009 import it_stackusage_009
from it_stackusage_010 import it_stackusage_010
from it_stackusage_011 import it_stackusage_011
from it_stackusage_012 import it_stackusage_012
from it_stackusage_013 import it_stackusage_013
from it_stackusage_014 import it_stackusage_014
from it_stackusage_015 import it_stackusage_015
from it_stackusage_016 import it_stackusage_016
from it_stackusage_017 import it_stackusage_017
from it_stackusage_018 import it_stackusage_018
from it_stackusage_019 import it_stackusage_019
from it_stackusage_020 import it_stackusage_020
from it_stackusage_021 import it_stackusage_021
from it_stackusage_022 import it_stackusage_022
from it_stackusage_023 import it_stackusage_023
from it_stackusage_031 import it_stackusage_031

it_stackusage_001()   # test_add_case 自注册 (镜像 It_los_task.c 中 ItLosXxx() 注册调用)
it_stackusage_002()
it_stackusage_003()
it_stackusage_004()
it_stackusage_005()
it_stackusage_006()
it_stackusage_007()
it_stackusage_008()
it_stackusage_009()
it_stackusage_010()
it_stackusage_011()
it_stackusage_012()
it_stackusage_013()
it_stackusage_014()
it_stackusage_015()
it_stackusage_016()
it_stackusage_017()
it_stackusage_018()
it_stackusage_019()
it_stackusage_020()
it_stackusage_021()
it_stackusage_022()
it_stackusage_023()
it_stackusage_031()


def it_suite_stackusage(only=None):
    return icunit_run(only)

if __name__ == "__main__":
    sys.exit(1 if it_suite_stackusage(sys.argv[1:] or None) else 0)
