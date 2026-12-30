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
'ItPreset014: apply_preset early return without a tier (1012/S3).'
import os
import re
import shutil
import subprocess

from os_test import (KLM, OUT, QEMU_VENDOR, TEST_FN_BUILDTOOL_RAMPRESET, TEST_FUNCTION,
                     TEST_LEVEL0, TEST_LOS, md5, record, test_add_case)


def test_case():
    wc = f"{OUT}/itp014.config"
    txt = re.sub(r"^LOSCFG_KERNEL_RAM_PRESET.*$", "", open(QEMU_VENDOR).read(), flags=re.M)
    open(wc, "w").write(txt)
    m1 = md5(wc)
    shutil.copy(wc, f"{KLM}/.config")
    e2 = {k: v for k, v in os.environ.items()}; e2.update({"CONFIG_": "LOSCFG_", "srctree": KLM})
    r = subprocess.run(["python3", f"{KLM}/tools/apply_preset.py"], cwd=KLM, env=e2, capture_output=True, text=True)
    m2 = md5(f"{KLM}/.config")
    checks = [('apply_preset early return without a tier', "rc=0", f"rc={r.returncode}", r.returncode == 0),
              ('.config unchanged byte for byte', 'md5 identical', f"{m1[:8]}=={m2[:8]}", m1 == m2)]
    record("ItPreset014", checks)


def it_preset_014():
    test_add_case("ItPreset014", test_case, TEST_LOS, TEST_FN_BUILDTOOL_RAMPRESET, TEST_LEVEL0, TEST_FUNCTION)
