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
'ItStackusage031: coverage re-run (coverage matrix; must be enabled explicitly).'
import os
import shutil

from os_test import (FX, TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, mk,
                     record, run, skip, test_add_case)


def test_case():
    if os.environ.get("LITEOS_SU_COVERAGE") != "1" or not shutil.which("coverage"):
        skip("ItStackusage031", 'LITEOS_SU_COVERAGE=1 not set or coverage.py missing (replay on demand)')
        return
    d = mk("ItStackusage031")
    cmds = [["--asm", f"{FX}/arm_syn.asm", "-j"],
            ["--asm", f"{FX}/arm_syn.asm", "-j", "-r", "3", "-sp", "-t", "FuncR,FuncM"],
            ["--asm", f"{FX}/arm_syn2.asm", "-j"],
            ["--asm", f"{FX}/riscv_syn.asm", "-j"],
            ["--asm", f"{FX}/riscv_syn2.asm", "-j"],
            ["--asm", f"{FX}/ring40.asm", "-j"],
            ["--asm", f"{FX}/arm_line.asm", "-m", "2", "-j"],
            ["--asm", f"{FX}/arm_tree.asm", "-sp", "-t", "TreeRoot", "-out", "-L", "60"]]
    ran = 0
    for c in cmds:
        if run(c).returncode == 0:
            ran += 1
    checks = [('coverage matrix replay', f"0 failed/{len(cmds)} items", f"{ran}/{len(cmds)} passed", ran == len(cmds))]
    record("ItStackusage031", checks)


def it_stackusage_031():
    test_add_case("ItStackusage031", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
