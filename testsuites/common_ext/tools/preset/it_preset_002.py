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
"""ItPreset002: savemenuconfig end-to-end across the three tiers (1002/FT-01).

The outputs itp002/<board>_<tier>.config are installed as vendor debug.config in the board stage.
"""
import os
import shutil

from os_test import (QEMU_VENDOR, TEST_FN_BUILDTOOL_RAMPRESET, TEST_FUNCTION, TEST_LEVEL0,
                     TEST_LOS, WS63_VENDOR, kload, mkcase, pty_make, record, test_add_case, tri)


def test_case():
    d = mkcase("itp002")
    checks = []
    for board, vendor in (("qemu", QEMU_VENDOR), ("ws63", WS63_VENDOR)):
        for tier in ("tiny", "small", "standard"):
            wf = f"{d}/{board}_{tier}.config"
            shutil.copy(vendor, wf)
            with open(wf, "a") as f:
                f.write("LOSCFG_KERNEL_RAM_PRESET=y\n")
                f.write(f"LOSCFG_KERNEL_RAM_PRESET_{tier.upper()}=y\n")
            rc, out = pty_make("savemenuconfig", os.path.abspath(wf))
            k = kload(wf)
            member = f"KERNEL_RAM_PRESET_{tier.upper()}"
            pv, mv = tri(k, "KERNEL_RAM_PRESET"), tri(k, member)
            txt = open(wf).read()
            no_managed_lines = ("BASE_CORE_TSK_LIMIT=" not in txt) and ("BASE_CORE_SWTMR_LIMIT=" not in txt)
            ok = rc == 0 and pv == 2 and mv == 2 and no_managed_lines
            checks.append((f"{board}_{tier} savemenuconfig", 'rc=0, PRESET=2, members=2, managed lines not written back',
                           f"rc={rc},PRESET={pv},{member}={mv}, managed lines{'none' if no_managed_lines else 'present'}", ok))
    record("ItPreset002", checks)


def it_preset_002():
    test_add_case("ItPreset002", test_case, TEST_LOS, TEST_FN_BUILDTOOL_RAMPRESET, TEST_LEVEL0, TEST_FUNCTION)
