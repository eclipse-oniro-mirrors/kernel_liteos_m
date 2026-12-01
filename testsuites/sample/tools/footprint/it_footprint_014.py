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
"""ItFootprint014: ws63 平台与双工具链发现测试 (rpt_path 为 ItFootprint023 的比对输入)."""
import json
import os

from os_test import (RVPATH, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     WOUT, mk, record, run, test_add_case)


def test_case():
    d = mk("ItFootprint014")
    r1 = run(["--out", WOUT, "--output", f"{d}/rpt_path"],
             env={"PATH": RVPATH + ":" + os.environ["PATH"]})
    ok1 = r1.returncode == 0 and "values measured" in r1.stdout
    r2 = run(["--out", WOUT, "--output", f"{d}/rpt_srctree"], env={"PATH": "/nonexistent"})
    ok2 = r2.returncode == 0 and "values measured" in r2.stdout
    j1 = json.load(open(f"{d}/rpt_path/summary.json"))["totals"]
    j2 = json.load(open(f"{d}/rpt_srctree/summary.json"))["totals"]
    same = all(j1[k] == j2[k] for k in ("ram_static", "stack", "dyn", "overhead", "ram_total"))
    exp = {"ram_static": 14359, "stack": 3072, "dyn": 10576, "overhead": 256}
    act = {k: j1.get(k) for k in exp}
    exact = act["stack"] == exp["stack"] and act["overhead"] == exp["overhead"]
    close = all(abs((act.get(k) or 0) - v) <= 300 for k, v in exp.items())
    checks = [("PATH 发现 rc+probe", "rc=0 probe 完成", f"rc={r1.returncode}", ok1),
              ("源树发现 rc+probe(空 PATH)", "rc=0 probe 完成", f"rc={r2.returncode}", ok2),
              ("两路径 totals 一致", "一致", "一致" if same else "不一致", same),
              ("基线值(stack/overhead 精确, static/dyn 树演进±300 内)", str(exp), str(act), exact and close)]
    open(f"{d}/stdout_path.txt", "w").write(r1.stdout)
    open(f"{d}/stdout_srctree.txt", "w").write(r2.stdout)
    record("ItFootprint014", checks)


def it_footprint_014():
    test_add_case("ItFootprint014", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
