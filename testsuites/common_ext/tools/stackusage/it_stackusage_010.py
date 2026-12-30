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
'ItStackusage010: CLI exit-code contract (W9).'
from os_test import (FX, TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, mk,
                     record, run, test_add_case)


def test_case():
    d = mk("ItStackusage010")
    a = f"{FX}/arm_syn.asm"
    cases = [('missing --asm', [], 2), ("--arch foo", ["--asm", a, "--arch", "foo"], 2),
             ("-m 5", ["--asm", a, "-m", "5"], 2),
             ("-r 0", ["--asm", a, "-r", "0", "-j"], 1), ("-r -3", ["--asm", a, "-r", "-3", "-j"], 1)]
    checks = []
    for name, args, exp in cases:
        r = run(args)
        ok = r.returncode == exp
        if exp == 1:
            ok = ok and "rec-depth must be >= 1" in r.stderr
        checks.append((name, f"rc={exp}", f"rc={r.returncode}", ok))
    r = run(["--asm", a, "-t", "FuncA"])
    checks.append(('-t without -sp: full mode', "rc=0", f"rc={r.returncode}", r.returncode == 0))
    record("ItStackusage010", checks)


def it_stackusage_010():
    test_add_case("ItStackusage010", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
