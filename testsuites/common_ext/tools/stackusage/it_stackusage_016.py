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
'ItStackusage016: real image on the physical board (W12, RISC-V; values follow the current baseline).'
from os_test import (TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, WASM,
                     have_real_images, load_json, mk, record, run, skip, test_add_case)


def test_case():
    if not have_real_images():
        skip("ItStackusage016", 'missing artifacts/ws63_baseline (run the board stage first)')
        return
    d = mk("ItStackusage016")
    r = run(["--asm", WASM, "-j"])
    j = load_json(d) if r.returncode == 0 else {}
    top = max((v for k, v in j.items() if k != "Interrupt"),
              key=lambda v: v["MaxCost"], default={})
    checks = [("rc=0", "0", str(r.returncode), r.returncode == 0),
              ('architecture detected as riscv', "riscv", "riscv" if "Architecture: riscv" in r.stderr else 'other',
               "Architecture: riscv" in r.stderr),
              ('statistics total=5471', "5471", 'present' if "total num = 5471" in r.stdout else 'none',
               "total num = 5471" in r.stdout),
              ("TOP1 testOsMemMemcpy002 Max=6512", "testOsMemMemcpy002/6512",
               f"{top.get('FuncName')}/{top.get('MaxCost')}",
               top.get("FuncName") == "testOsMemMemcpy002" and top.get("MaxCost") == 6512)]
    record("ItStackusage016", checks)


def it_stackusage_016():
    test_add_case("ItStackusage016", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
