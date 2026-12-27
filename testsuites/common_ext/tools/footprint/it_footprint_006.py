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
"""ItFootprint006: report.md 十节结构与留痕测试."""
import re

from os_test import (OUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, mk,
                     record, test_add_case)


def test_case():
    d = mk("ItFootprint006")
    r = open(f"{OUT}/it003/rpt/report.md").read()
    secs = ["统计说明", "汇总", "子模块明细", "动态申请明细", "动态项分类总览", "内存池布局",
            "排除项", "段对账", "告警", "输入与一致性"]
    miss = [s for s in secs if s not in r]
    import zipfile
    z = zipfile.ZipFile(f"{OUT}/it003/rpt/footprint.xlsx")
    ntabs = len(z.namelist())
    checks = [("十节齐全", "齐全", "缺 " + str(miss) if miss else "齐全", not miss),
              ("板级宏合并留痕(+N 宏)", "在位", "在位" if re.search(r"\+\d+ 宏", r) else "缺失",
               bool(re.search(r"\+\d+ 宏", r))),
              ("sizeof 来源: probe 编译实测", "在位", "在位" if "probe 编译实测" in r else "缺失",
               "probe 编译实测" in r),
              ("xlsx ≥5 页签", "≥5", str(ntabs), ntabs >= 5)]
    record("ItFootprint006", checks)


def it_footprint_006():
    test_add_case("ItFootprint006", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
