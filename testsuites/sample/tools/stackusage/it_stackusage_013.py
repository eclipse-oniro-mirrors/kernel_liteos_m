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
"""ItStackusage013: 单点入口缺失容错测试 (W10+补充 U9)."""
from os_test import (FX, TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, mk,
                     record, run, test_add_case)


def test_case():
    d = mk("ItStackusage013")
    r1 = run(["--asm", f"{FX}/arm_syn.asm", "-sp", "-t", "NoSuchFuncXyz"])
    r2 = run(["--asm", f"{FX}/arm_syn.asm", "-sp", "-t", "FuncA,NoSuchXyz,FuncB", "-out"])
    checks = [("缺失入口 rc=0 继续分析", "0", str(r1.returncode), r1.returncode == 0),
              ("stderr 报 not found", "Entry function not found: NoSuchFuncXyz",
               "在" if "Entry function not found: NoSuchFuncXyz" in r1.stderr else "无",
               "Entry function not found: NoSuchFuncXyz" in r1.stderr),
              ("混合入口存在项正常出表", "FuncA/FuncB 两行",
               f"{sum(1 for ln in r2.stdout.splitlines() if ln.startswith(('FuncA ', 'FuncB ')))} 行",
               sum(1 for ln in r2.stdout.splitlines() if ln.startswith(("FuncA ", "FuncB "))) == 2)]
    record("ItStackusage013", checks)


def it_stackusage_013():
    test_add_case("ItStackusage013", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
