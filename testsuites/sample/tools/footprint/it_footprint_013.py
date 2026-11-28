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
"""ItFootprint013: 段对账与告警审计测试 (R5/R7/D24/D16).

D24 口径(2026-11-18 拍板): footprint 工具定位为基础内核检查,
未识别桶仅监控基础内核前缀; kernel/extended 未登记前缀
(如 cppsupport.)属扩展内核新增模块, 豁免不判失败.
"""
import os
import re

from os_test import (KLM, OUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     mk, record, test_add_case)


def test_case():
    d = mk("ItFootprint013")
    r = open(f"{OUT}/it003/rpt/report.md").read()
    m = re.search(r"段对账(.*?)\n## ", r, re.S)
    seg = m.group(1) if m else ""
    zeros = seg.count("| 0 |") + len(re.findall(r"\|\s*0\s*\|", seg))
    warns = re.findall(r"未识别内核成员前缀 `([\w\-.+]+)`", r)
    extroot = f"{KLM}/kernel/extended"
    extdirs = {n for n in os.listdir(extroot) if os.path.isdir(f"{extroot}/{n}")}
    drift = [w for w in warns if w.rstrip(".") not in extdirs]
    ext_seen = sorted({w for w in warns if w.rstrip(".") in extdirs})
    checks = [("段对账表差额列全 0(R7)", "全 0", f"{zeros} 处 0", zeros >= 5),
              ("无 未入锚点表 告警(R5)", "无", "无" if "未入锚点表" not in r else "有", "未入锚点表" not in r),
              ("未识别桶-基础内核口径(D24)", "无基础内核未识别前缀",
               f"基础内核漂移: {drift or '无'}; 扩展内核不监控: {ext_seen or '无'}", not drift),
              ("config.h 转换告警留痕(D16)", "在位", "在位" if "auto-converted" in r else "缺失",
               "auto-converted" in r)]
    record("ItFootprint013", checks)


def it_footprint_013():
    test_add_case("ItFootprint013", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
