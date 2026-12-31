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
'ItPreset013: defaults of the TINY tier combined with an explicit SWTMR=y (1011/S1, D5).'
import os
import re

from os_test import (OUT, QEMU_VENDOR, TEST_FN_BUILDTOOL_RAMPRESET, TEST_FUNCTION, TEST_LEVEL0,
                     TEST_LOS, ival, kload, pty_make, record, test_add_case, tri)


def test_case():
    wc = f"{OUT}/itp013.config"
    txt = open(QEMU_VENDOR).read()
    txt = re.sub(r"^LOSCFG_KERNEL_RAM_PRESET.*$", "", txt, flags=re.M)
    txt = re.sub(r"^LOSCFG_BASE_CORE_SWTMR_LIMIT=.*$", "", txt, flags=re.M)
    txt += "LOSCFG_KERNEL_RAM_PRESET=y\nLOSCFG_KERNEL_RAM_PRESET_TINY=y\nLOSCFG_BASE_CORE_SWTMR=y\n"
    open(wc, "w").write(txt)
    k = kload(wc)
    isr, lim, swtmr = tri(k, "BASE_CORE_SWTMR_IN_ISR"), ival(k, "BASE_CORE_SWTMR_LIMIT"), tri(k, "BASE_CORE_SWTMR")
    checks = [('direct evaluation of SWTMR_IN_ISR', "2", str(isr), isr == 2),
              ('direct evaluation of SWTMR_LIMIT', "2", str(lim), lim == "2"),
              ('direct evaluation of SWTMR (explicit y)', "2", str(swtmr), swtmr == 2)]
    rc, _ = pty_make("savemenuconfig", os.path.abspath(wc))
    k2 = kload(wc)
    swtmr2 = tri(k2, "BASE_CORE_SWTMR")
    txt2 = open(wc).read()
    checks.append(('savemenuconfig rerun', "rc=0", f"rc={rc}", rc == 0))
    checks.append(('explicit SWTMR=y cleared (the tier takes over with n)', 'SWTMR=n with no explicit line',
                   f"SWTMR={swtmr2}, explicit lines{'none' if 'LOSCFG_BASE_CORE_SWTMR=y' not in txt2 else 'yes'}",
                   swtmr2 == 0 and "LOSCFG_BASE_CORE_SWTMR=y" not in txt2))
    record("ItPreset013", checks)


def it_preset_013():
    test_add_case("ItPreset013", test_case, TEST_LOS, TEST_FN_BUILDTOOL_RAMPRESET, TEST_LEVEL0, TEST_FUNCTION)
