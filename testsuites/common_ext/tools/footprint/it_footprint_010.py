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
'ItFootprint010: offline replay with --sizeof-table (needs it010/sizeof_inject.json from gen_inputs.py).'
import json

from os_test import (OUT, QOUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     mk, record, run, test_add_case)


def test_case():
    d = mk("it010")
    inject = f"{OUT}/it010/sizeof_inject.json"
    r = run(["--out", QOUT, "--sizeof-table", inject, "--output", f"{d}/rpt_inject"],
            env={"PATH": "/nonexistent"})
    jp = json.load(open(f"{OUT}/it003/rpt/summary.json"))["totals"]
    ji = json.load(open(f"{d}/rpt_inject/summary.json"))["totals"]
    five = ["ram_static", "stack", "dyn", "overhead", "ram_total"]
    same = all(jp[k] == ji[k] for k in five)
    rpt = open(f"{d}/rpt_inject/report.md").read()
    checks = [('rc without a compiler', "0", str(r.returncode), r.returncode == 0),
              ('no probe line on stdout', 'none', 'none' if "values measured" not in r.stdout else 'yes',
               "values measured" not in r.stdout),
              ('report header sizeof source = internal injection', 'present', 'present' if 'internal injection' in rpt else 'missing', 'internal injection' in rpt),
              ('injection agrees with the probe on five metrics', 'consistent', 'consistent' if same else 'inconsistent', same)]
    open(f"{d}/stdout.txt", "w").write(r.stdout + r.stderr)
    record("ItFootprint010", checks)


def it_footprint_010():
    test_add_case("ItFootprint010", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
