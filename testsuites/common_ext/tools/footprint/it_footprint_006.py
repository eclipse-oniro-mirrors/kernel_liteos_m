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
'ItFootprint006: the ten-section structure of report.md and its audit trail.'
import re

from os_test import (OUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, mk,
                     record, test_add_case)


def test_case():
    d = mk("ItFootprint006")
    r = open(f"{OUT}/it003/rpt/report.md").read()
    secs = ['\u7edf\u8ba1\u8bf4\u660e', '\u6c47\u603b', '\u5b50\u6a21\u5757\u660e\u7ec6', '\u52a8\u6001\u7533\u8bf7\u660e\u7ec6', '\u52a8\u6001\u9879\u5206\u7c7b\u603b\u89c8', '\u5185\u5b58\u6c60\u5e03\u5c40',
            '\u6392\u9664\u9879', '\u6bb5\u5bf9\u8d26', '\u544a\u8b66', '\u8f93\u5165\u4e0e\u4e00\u81f4\u6027']
    miss = [s for s in secs if s not in r]
    import zipfile
    z = zipfile.ZipFile(f"{OUT}/it003/rpt/footprint.xlsx")
    ntabs = len(z.namelist())
    checks = [('all ten sections present', 'complete', 'missing ' + str(miss) if miss else 'complete', not miss),
              ('board macro merge recorded (+N macros)', 'present', 'present' if re.search('\\+\\d+ \u5b8f', r) else 'missing',
               bool(re.search('\\+\\d+ \u5b8f', r))),
              ('sizeof source: measured by probe build', 'present', 'present' if 'probe \u7f16\u8bd1\u5b9e\u6d4b' in r else 'missing',
               'probe \u7f16\u8bd1\u5b9e\u6d4b' in r),
              ('xlsx with at least 5 sheets', "≥5", str(ntabs), ntabs >= 5)]
    record("ItFootprint006", checks)


def it_footprint_006():
    test_add_case("ItFootprint006", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
