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
"""ItFootprint003: --out 零参数一键测试 (it003 产物为 005/006/008/013 后继用例输入)."""
import os

from os_test import (QOUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, mk,
                     record, run, test_add_case)


def test_case():
    d = mk("it003")
    r = run(["--out", QOUT, "--output", f"{d}/rpt"])
    o = r.stdout
    tri = all(os.path.exists(f"{d}/rpt/{f}") for f in ("report.md", "footprint.xlsx", "summary.json"))
    checks = [("rc", "0", str(r.returncode), r.returncode == 0),
              ("inputs 两行(config 带 auto-converted)", "2 行", str(o.count("inputs:")) + " 行含 " + str("auto-converted" in o),
               "auto-converted from config.h" in o),
              ("probe 回显 16 values measured", "在位", "在位" if "16 values measured" in o else "缺失",
               "16 values measured" in o),
              ("RAM 构成+合计三行", "在位", "在位" if ("RAM 构成" in o and "RAM 合计" in o) else "缺失",
               "RAM 构成" in o and "RAM 合计" in o),
              ("report written 末行", "在位", "在位" if "report written" in o else "缺失", "report written" in o),
              ("三件套产物", "在位", "在位" if tri else "缺失", tri)]
    open(f"{d}/stdout.txt", "w").write(o + r.stderr)
    record("ItFootprint003", checks)


def it_footprint_003():
    test_add_case("ItFootprint003", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
