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
'ItPreset004: platform retention under allnoconfig (1004/FT-03, D3 two-step method).'
import os
import shutil

from os_test import (KLM, OUT, QEMU_VENDOR, TEST_FN_BUILDTOOL_RAMPRESET, TEST_FUNCTION,
                     TEST_LEVEL0, TEST_LOS, WS63_VENDOR, mkcase, record, sh, test_add_case)


def test_case():
    d = mkcase("ItPreset004")
    saved = f"{KLM}/.config"
    bak = None
    if os.path.exists(saved):
        bak = f"{OUT}/.config.pre_itp004.bak"; shutil.copy(saved, bak)
    checks = []
    for board, vendor in (("qemu", QEMU_VENDOR), ("ws63", WS63_VENDOR)):
        r = sh(["make", "-C", KLM, "allnoconfig", f"CONFIG={vendor}"])
        cfg = open(f"{KLM}/.config").read() if os.path.exists(f"{KLM}/.config") else ""
        plat = "LOSCFG_PLATFORM_QEMU_ARM_VIRT_CM4=y" if board == "qemu" else "LOSCFG_PLATFORM_WS63_M=y"
        checks.append((f"{board} allnoconfig rc", "0", str(r.returncode), r.returncode == 0))
        checks.append((f"{board} platform retained", plat, plat if plat in cfg else 'lost', plat in cfg))
        for sym in ("LOSCFG_SHELL=y", "LOSCFG_FS_VFS=y", "LOSCFG_KERNEL_TEST=y"):
            checks.append((f"{board} feature items {sym} off", "not set", sym if sym in cfg else "off", sym not in cfg))
    record("ItPreset004", checks)
    if bak:
        shutil.copy(bak, saved)


def it_preset_004():
    test_add_case("ItPreset004", test_case, TEST_LOS, TEST_FN_BUILDTOOL_RAMPRESET, TEST_LEVEL0, TEST_FUNCTION)
