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
'ItFootprint005: summary.json contract.'
import json

from os_test import (OUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, mk,
                     record, test_add_case)


def test_case():
    d = mk("ItFootprint005")
    j = json.load(open(f"{OUT}/it003/rpt/summary.json"))
    inputs_keys = set(j.get("inputs", {}))
    totals_keys = set(j.get("totals", {}))
    need_in = {"map", "map_mtime", "config", "config_mtime"}
    need_tot = {"ram_static", "stack", "heap", "dyn", "overhead", "ram_total", "ram_total_overhead"}
    groups = j.get("groups", {})
    numeric = all(isinstance(v, (int, float)) for v in j.get("totals", {}).values()) and \
              all(isinstance(v, (int, float)) for g in groups.values() for v in (g.values() if isinstance(g, dict) else [g]))
    checks = [('inputs has four keys', str(sorted(need_in)), str(sorted(inputs_keys)), need_in <= inputs_keys),
              ('totals has seven keys', str(sorted(need_tot)), str(sorted(totals_keys)), need_tot <= totals_keys),
              ('groups covers the non-empty groups', '11-12 groups', f"{len(groups)} groups", len(groups) >= 11),
              ('numeric', 'yes', 'yes' if numeric else 'no', numeric)]
    json.dump(j, open(f"{d}/summary_echo.json", "w"), indent=1)
    record("ItFootprint005", checks)


def it_footprint_005():
    test_add_case("ItFootprint005", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
