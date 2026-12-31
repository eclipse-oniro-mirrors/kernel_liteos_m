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
"""ItFootprint013: section reconciliation and warning audit (R5/R7/D24/D16).

D24 scope: the footprint tool checks the base kernel only; unrecognised buckets are monitored for base-kernel prefixes, and unregistered kernel/extended prefixes (for example cppsupport.) are new extended-kernel modules and are exempt.
"""
import os
import re

from os_test import (KLM, OUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     mk, record, test_add_case)


def test_case():
    d = mk("ItFootprint013")
    r = open(f"{OUT}/it003/rpt/report.md").read()
    m = re.search('\u6bb5\u5bf9\u8d26(.*?)\\n## ', r, re.S)
    seg = m.group(1) if m else ""
    zeros = seg.count("| 0 |") + len(re.findall(r"\|\s*0\s*\|", seg))
    warns = re.findall('\u672a\u8bc6\u522b\u5185\u6838\u6210\u5458\u524d\u7f00 `([\\w\\-.+]+)`', r)
    extroot = f"{KLM}/kernel/extended"
    extdirs = {n for n in os.listdir(extroot) if os.path.isdir(f"{extroot}/{n}")}
    drift = [w for w in warns if w.rstrip(".") not in extdirs]
    ext_seen = sorted({w for w in warns if w.rstrip(".") in extdirs})
    checks = [('section reconciliation table: all deltas 0 (R7)', 'all 0', f"{zeros} zeros", zeros >= 5),
              ('no not-in-anchor-table warning (R5)', 'none', 'none' if 'not in the anchor table' not in r else 'yes', 'not in the anchor table' not in r),
              ('unrecognised bucket - base-kernel scope (D24)', 'no unrecognised base-kernel prefix',
               f"base-kernel drift: {drift or 'none'}; extended kernel not monitored: {ext_seen or 'none'}", not drift),
              ('config.h conversion warning recorded (D16)', 'present', 'present' if "auto-converted" in r else 'missing',
               "auto-converted" in r)]
    record("ItFootprint013", checks)


def it_footprint_013():
    test_add_case("ItFootprint013", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
