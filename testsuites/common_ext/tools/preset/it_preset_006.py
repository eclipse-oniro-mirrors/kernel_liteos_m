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
'ItPreset006: apply_preset defence against selecting two tiers (2002/FT-04, dead defensive code item 9).'
import os
import re
import shutil
import subprocess

from os_test import (KENV, KLM, OUT, QEMU_VENDOR, TEST_FN_BUILDTOOL_RAMPRESET, TEST_FUNCTION,
                     TEST_LEVEL0, TEST_LOS, mkcase, record, test_add_case, tri)


def test_case():
    d = mkcase("ItPreset006")
    dp = f"{OUT}/dual_preset.config"
    txt = open(QEMU_VENDOR).read()
    txt = re.sub(r"^LOSCFG_KERNEL_RAM_PRESET.*$", "", txt, flags=re.M)
    txt += "LOSCFG_KERNEL_RAM_PRESET=y\nLOSCFG_KERNEL_RAM_PRESET_TINY=y\nLOSCFG_KERNEL_RAM_PRESET_SMALL=y\n"
    open(dp, "w").write(txt)
    shutil.copy(dp, f"{KLM}/.config")
    e2 = {k: v for k, v in os.environ.items()}
    e2.update({"CONFIG_": "LOSCFG_", "srctree": KLM})
    r = subprocess.run(["python3", f"{KLM}/tools/apply_preset.py"], cwd=KLM, env=e2, capture_output=True, text=True)
    os.environ.update(KENV)
    from kconfiglib import Kconfig
    k = Kconfig(filename=f"{KLM}/Kconfig", warn=False); k.warn = False
    k.load_config(dp)
    k.syms["KERNEL_RAM_PRESET_TINY"].set_value(2)
    k.syms["KERNEL_RAM_PRESET_SMALL"].set_value(2)
    t, s = tri(k, "KERNEL_RAM_PRESET_TINY"), tri(k, "KERNEL_RAM_PRESET_SMALL")
    checks = [('two .config selections go through apply_preset (defect 9)', 'rc=0, the choices are merged exclusively', f"rc={r.returncode}", r.returncode == 0),
              ('API double-set re-check', 'forced back to a single selection', f"TINY={t},SMALL={s}", (t == 2) != (s == 2))]
    record("ItPreset006", checks)


def it_preset_006():
    test_add_case("ItPreset006", test_case, TEST_LOS, TEST_FN_BUILDTOOL_RAMPRESET, TEST_LEVEL0, TEST_FUNCTION)
