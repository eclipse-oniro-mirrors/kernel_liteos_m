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
'ItStackusage012: single-point peak and call tree on a real emulator image (W10).'
from os_test import (QASM, TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     have_real_images, mk, record, run, skip, test_add_case)


def test_case():
    if not have_real_images():
        skip("ItStackusage012", 'missing artifacts/qemu_baseline (run the board stage first)')
        return
    d = mk("ItStackusage012")
    r = run(["--asm", QASM, "-sp", "-t", "OsIdleTask", "-out"])
    row = next((ln for ln in r.stdout.splitlines() if ln.startswith("OsIdleTask ")), "")
    tree = [ln for ln in r.stdout.splitlines() if "symbol+--<" in ln]
    checks = [("rc=0", "0", str(r.returncode), r.returncode == 0),
              ('OsIdleTask peak=2904', "2904", row.split()[1] if row else 'no row', "2904" in row),
              ('call tree expanded with symbol+-- indentation', '>0 nodes', f"{len(tree)} nodes", len(tree) > 0),
              ('tree carries the *Rec/*Tail markers', 'present', 'present' if "*Rec" in r.stdout else 'none', "*Rec" in r.stdout),
              ('depth>15 truncated (ellipsis)', 'present', 'present' if "..." in row else 'none', "..." in row)]
    record("ItStackusage012", checks)


def it_stackusage_012():
    test_add_case("ItStackusage012", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
