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
'ItFootprint016: R10 zero-dependency audit (import whitelist = the standard library plus the four src modules).'
import ast
import os
import sys

from os_test import (FP, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, mk,
                     record, test_add_case)


def test_case():
    d = mk("ItFootprint016")
    allowed_std = set(getattr(sys, "stdlib_module_names", ())) | {"operator"}
    allowed_local = {"src", "input", "anchors", "scope", "output"}
    bad = []
    for root, _, fs in os.walk(FP):
        if "__pycache__" in root:
            continue
        for fn in fs:
            if not fn.endswith(".py"):
                continue
            tree = ast.parse(open(os.path.join(root, fn)).read())
            for node in ast.walk(tree):
                if isinstance(node, ast.Import):
                    for a in node.names:
                        mod = a.name.split(".")[0]
                        if mod not in allowed_std and mod not in allowed_local:
                            bad.append(f"{fn}:{mod}")
                elif isinstance(node, ast.ImportFrom) and node.module:
                    mod = node.module.split(".")[0]
                    if mod not in allowed_std and mod not in allowed_local:
                        bad.append(f"{fn}:{mod}")
    checks = [('import whitelist (standard library plus the four src modules)', 'no third-party dependency', 'violation: ' + str(bad) if bad else 'no third-party dependency', not bad)]
    record("ItFootprint016", checks)


def it_footprint_016():
    test_add_case("ItFootprint016", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
