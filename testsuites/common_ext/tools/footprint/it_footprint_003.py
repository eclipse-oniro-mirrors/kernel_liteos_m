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
'ItFootprint003: one-shot --out run with no other arguments (its output feeds cases 005/006/008/013).'
import os

from os_test import (QOUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, mk,
                     record, run, test_add_case)


def test_case():
    d = mk("it003")
    r = run(["--out", QOUT, "--output", f"{d}/rpt"])
    o = r.stdout
    tri = all(os.path.exists(f"{d}/rpt/{f}") for f in ("report.md", "footprint.xlsx", "summary.json"))
    checks = [("rc", "0", str(r.returncode), r.returncode == 0),
              ('inputs has two lines (config with auto-converted)', '2 lines', str(o.count("inputs:")) + ' lines contain ' + str("auto-converted" in o),
               "auto-converted from config.h" in o),
              ('probe echoes 16 values measured', 'present', 'present' if "16 values measured" in o else 'missing',
               "16 values measured" in o),
              ('RAM composition plus total: three lines', 'present', 'present' if ('RAM \u6784\u6210' in o and 'RAM \u5408\u8ba1' in o) else 'missing',
               'RAM \u6784\u6210' in o and 'RAM \u5408\u8ba1' in o),
              ('last line of report written', 'present', 'present' if "report written" in o else 'missing', "report written" in o),
              ('three artifacts', 'present', 'present' if tri else 'missing', tri)]
    open(f"{d}/stdout.txt", "w").write(o + r.stderr)
    record("ItFootprint003", checks)


def it_footprint_003():
    test_add_case("ItFootprint003", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
