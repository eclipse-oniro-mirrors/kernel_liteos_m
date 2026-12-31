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
'ItStackusage015: -irq interrupt stack on a real emulator image (W11; values follow the current baseline).'
from os_test import (QASM, TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     have_real_images, load_json, mk, record, run, skip, test_add_case)


def test_case():
    if not have_real_images():
        skip("ItStackusage015", 'missing artifacts/qemu_baseline (run the board stage first)')
        return
    d = mk("ItStackusage015")
    open(f"{d}/my.ini", "w").write("Interrupt_entry: HalExcHandleEntry\nInterrupt_isr: 15: SysTick_Handler\n")
    r = run(["--asm", QASM, "-irq", "-j", "--config", f"{d}/my.ini"])
    got = load_json(d).get("Interrupt") if r.returncode == 0 else None
    exp = {"TotalStackCost": 3432, "EntryCost": 3424, "IsrCosts": {"15": 8}}
    checks = [("rc=0", "0", str(r.returncode), r.returncode == 0),
              ('Interrupt summary (total = entry + max ISR)', str(exp), str(got), got == exp)]
    record("ItStackusage015", checks)


def it_stackusage_015():
    test_add_case("ItStackusage015", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
