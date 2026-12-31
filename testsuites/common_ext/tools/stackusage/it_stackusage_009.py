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
'ItStackusage009: RISC-V architecture and instruction anchors (W8, auto-detection, c.push and overwrite).'
from os_test import (FX, TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, funcs,
                     load_json, mk, record, run, test_add_case)


def test_case():
    d = mk("ItStackusage009")
    r = run(["--asm", f"{FX}/riscv_syn.asm", "-j"])
    m = funcs(load_json(d)) if r.returncode == 0 else {}
    r2 = run(["--asm", f"{FX}/riscv_syn.asm", "--arch", "arm"])
    checks = [('architecture auto-detected as riscv', "riscv", "riscv" if "Architecture: riscv" in r.stderr else 'other',
               "Architecture: riscv" in r.stderr),
              ("RvA Max=48(32+16)", "48", str(m.get("RvA", [{}])[0].get("MaxCost")),
               m.get("RvA", [{}])[0].get("MaxCost") == 48),
              ('RvTail tail call takes max=24', "24", str(m.get("RvTail", [{}])[0].get("MaxCost")),
               m.get("RvTail", [{}])[0].get("MaxCost") == 24),
              ("RvPush c.push Local=16", "16", str(m.get("RvPush", [{}])[0].get("LocalCost")),
               m.get("RvPush", [{}])[0].get("LocalCost") == 16),
              ('--arch arm override rc=0', "0", str(r2.returncode), r2.returncode == 0)]
    record("ItStackusage009", checks)


def it_stackusage_009():
    test_add_case("ItStackusage009", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
