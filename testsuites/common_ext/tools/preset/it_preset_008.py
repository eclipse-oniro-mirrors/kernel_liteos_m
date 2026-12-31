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
'ItPreset008: retention of board-level and non-managed symbols (1006/FT-06, D2 clears only managed user_value).'
from os_test import (OUT, TEST_FN_BUILDTOOL_RAMPRESET, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     record, test_add_case)


def test_case():
    checks = []
    qs = open(f"{OUT}/itp002/qemu_standard.config").read()
    for sym in ("LOSCFG_PLATFORM_QEMU_ARM_VIRT_CM4=y", "LOSCFG_CORTEX_M_SYSTICK=y", "LOSCFG_CORTEX_M_NVIC=y",
                "LOSCFG_HWI_PRE_POST_PROCESS=y"):
        checks.append((f"qemu STD keeps {sym}", 'present', 'present' if sym in qs else 'lost', sym in qs))
    checks.append(('qemu STD excludes LOSCFG_KERNEL_TEST (upstream !1319 tier dependency)', 'excluded',
                   'excluded' if "LOSCFG_KERNEL_TEST=y" not in qs else 'present', "LOSCFG_KERNEL_TEST=y" not in qs))
    ws = open(f"{OUT}/itp002/ws63_standard.config").read()
    for sym in ("LOSCFG_PLATFORM_WS63_M=y", "LOSCFG_DW_APB_TIMER=y", "LOSCFG_BASE_IPC_RWSEM=y"):
        checks.append((f"ws63 STD keeps {sym}", 'present', 'present' if sym in ws else 'lost', sym in ws))
    checks.append(('ws63 STD excludes LOSCFG_KERNEL_TEST (upstream !1319 tier dependency)', 'excluded',
                   'excluded' if "LOSCFG_KERNEL_TEST=y" not in ws else 'present', "LOSCFG_KERNEL_TEST=y" not in ws))
    record("ItPreset008", checks)


def it_preset_008():
    test_add_case("ItPreset008", test_case, TEST_LOS, TEST_FN_BUILDTOOL_RAMPRESET, TEST_LEVEL0, TEST_FUNCTION)
