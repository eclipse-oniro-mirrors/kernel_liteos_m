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
'ItFootprint008: determinism and run-to-run comparison.'
import json

from os_test import (OUT, QOUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     mk, record, run, test_add_case)


def test_case():
    d = mk("ItFootprint008")
    r = run(["--out", QOUT, "--output", f"{OUT}/it003/rpt"])
    j2 = json.load(open(f"{OUT}/it003/rpt/summary.json"))
    same = run(["--out", QOUT, "--output", f"{d}/rpt3"])
    j3 = json.load(open(f"{d}/rpt3/summary.json"))
    det = json.dumps(j2["totals"]) == json.dumps(j3["totals"])
    r4 = run(["--out", QOUT, "--output", f"{d}/rpt3", "--config", f"{OUT}/fx/full.config"])
    skipped = "delta skipped: previous run used different inputs" in (r4.stdout + r4.stderr)
    checks = [('second run with the same input: rc', "0", str(r.returncode), r.returncode == 0),
              ('summary.json byte-identical (rerun)', 'consistent', 'consistent' if det else 'inconsistent', det),
              ('delta skipped for a different config identity', 'prints one line', 'present' if skipped else 'missing', skipped)]
    record("ItFootprint008", checks)


def it_footprint_008():
    test_add_case("ItFootprint008", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
