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
'ItPreset009: static check of the los_config.h fallback defaults (1007/FT-07, D9).'
import re

from os_test import (KLM, TEST_FN_BUILDTOOL_RAMPRESET, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     record, test_add_case)


def test_case():
    h = open(f"{KLM}/kernel/include/los_config.h").read()
    checks = []
    for sym in ("LOSCFG_BASE_IPC_SEM", "LOSCFG_BASE_IPC_MUX", "LOSCFG_BASE_IPC_QUEUE", "LOSCFG_BASE_CORE_SWTMR"):
        pat = re.search(rf"#ifndef {sym}[ \t]*\n[^\n]*#define {sym}[ \t]+(\d+)", h)
        v = pat.group(1) if pat else 'no fallback'
        checks.append((f"{sym} fallback", "0", v, v == "0"))
    record("ItPreset009", checks)


def it_preset_009():
    test_add_case("ItPreset009", test_case, TEST_LOS, TEST_FN_BUILDTOOL_RAMPRESET, TEST_LEVEL0, TEST_FUNCTION)
