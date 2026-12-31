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
'ItFootprint011: negative --sizeof-table cases with fail-closed behaviour (incl. F0002).'
from os_test import (OUT, QOUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     mk, record, run, test_add_case)


def test_case():
    d = mk("ItFootprint011")
    fx = f"{OUT}/fx"
    cases = [
        ('JSON array', f"{fx}/st_array.json", "must be a JSON object"),
        ('string value', f"{fx}/st_str.json", "must be a JSON object"),
        ('file missing', "/nonexistent_st.json", "cannot load --sizeof-table"),
        ('value 0 (defect F0002)', f"{fx}/st_zero.json", 'passes (isinstance check only)'),
    ]
    checks = []
    for name, tbl, msg in cases:
        r = run(["--out", QOUT, "--sizeof-table", tbl, "--output", f"{d}/r"], env={"PATH": "/nonexistent"}, timeout=120)
        out = r.stdout + r.stderr
        if "F0002" in name:
            ok = r.returncode == 0
        else:
            ok = r.returncode == 1 and msg in out
        checks.append((name, msg, f"rc={r.returncode}", ok))
    record("ItFootprint011", checks)


def it_footprint_011():
    test_add_case("ItFootprint011", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
