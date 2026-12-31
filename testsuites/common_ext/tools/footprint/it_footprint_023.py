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
'ItFootprint023: physical-board source-tree toolchain discovery branch (V13b; needs rpt_path from ItFootprint014).'
import json

from os_test import (OUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, WOUT,
                     mk, record, run, test_add_case)


def test_case():
    d = mk("ItFootprint023")
    r = run(["--out", WOUT, "--output", f"{d}/rpt"], env={"PATH": "/nonexistent"})
    ok = r.returncode == 0 and "values measured" in r.stdout
    j = json.load(open(f"{d}/rpt/summary.json"))["totals"]
    j14 = json.load(open(f"{OUT}/ItFootprint014/rpt_path/summary.json"))["totals"]
    same = all(j[k] == j14[k] for k in ("ram_static", "stack", "dyn", "overhead"))
    checks = [('empty PATH with --out (source-tree discovery)', 'rc=0 and the probe completes', f"rc={r.returncode}", ok),
              ('totals agree with PATH discovery (V13b)', 'consistent', 'consistent' if same else 'inconsistent', same)]
    record("ItFootprint023", checks)


def it_footprint_023():
    test_add_case("ItFootprint023", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
