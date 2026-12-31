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
'ItStackusage014: -L/-l call-tree filtering (W10 plus U7, synthetic tree and real image).'
from os_test import (FX, QASM, TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     have_real_images, mk, record, run, test_add_case)


def test_case():
    d = mk("ItStackusage014")

    def nodes(extra):
        r = run(["--asm", f"{FX}/arm_tree.asm", "-sp", "-t", "TreeRoot", "-out"] + extra)
        return len([ln for ln in r.stdout.splitlines() if "symbol+--<" in ln])
    base, l60, l100, f13, f100 = nodes([]), nodes(["-L", "60"]), nodes(["-L", "100"]), \
        nodes(["-l", "13"]), nodes(["-l", "100"])
    checks = [('baseline tree with 3 nodes', "3", str(base), base == 3),
              ('-L 60 keeps only children with max>=60', "2", str(l60), l60 == 2),
              ('-L 100 keeps the root', "1", str(l100), l100 == 1),
              ('-l 13 keeps only children with local>=13', "2", str(f13), f13 == 2),
              ('-l 100 keeps the root', "1", str(f100), f100 == 1)]
    if have_real_images():
        r = run(["--asm", QASM, "-sp", "-t", "OsIdleTask", "-out"])
        b = len([ln for ln in r.stdout.splitlines() if "symbol+--<" in ln])
        r2 = run(["--asm", QASM, "-sp", "-t", "OsIdleTask", "-out", "-L", "512"])
        a = len([ln for ln in r2.stdout.splitlines() if "symbol+--<" in ln])
        checks.append(('real image converges at -L 512 nodes', f"<{b}", f"{a} (baseline {b})", 0 < a < b))
    record("ItStackusage014", checks)


def it_stackusage_014():
    test_add_case("ItStackusage014", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
