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
'ItFootprint001: footprint infrastructure and structure.'
import os
import sys

from os_test import (FP, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, record,
                     test_add_case)


def test_case():
    files = ["footprint.py", "src/input.py", "src/anchors.py", "src/scope.py", "src/output.py",
             "README.md", "README_zh.md"]
    checks = [('file present: ' + f, 'present', 'present' if os.path.exists(f"{FP}/{f}") else 'missing',
               os.path.exists(f"{FP}/{f}")) for f in files]
    sys.path.insert(0, f"{FP}/src")
    os.environ["CONFIG_"] = "LOSCFG_"
    from anchors import DEFAULT_ANCHORS
    from scope import DEFAULT_SCOPE
    checks.append(('anchor table entries', "23", str(len(DEFAULT_ANCHORS)), len(DEFAULT_ANCHORS) == 23))
    checks.append(('group prefixes', "12", str(len(DEFAULT_SCOPE['group_prefixes'])), len(DEFAULT_SCOPE['group_prefixes']) == 12))
    record("ItFootprint001", checks)


def it_footprint_001():
    test_add_case("ItFootprint001", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
