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
'ItPreset007: vendor explicit values take effect at build time (1005/FT-05, D10 explicit value overrides the tier default).'
import os
import re
import shutil
import subprocess

from os_test import (KENV, KLM, OUT, TEST_FN_BUILDTOOL_RAMPRESET, TEST_FUNCTION, TEST_LEVEL0,
                     TEST_LOS, ival, kload, mkcase, pty_make, record, test_add_case)


def test_case():
    d = mkcase("ItPreset007")
    wc = f"{OUT}/itp007.config"
    shutil.copy(f"{OUT}/itp002/qemu_standard.config", wc)
    with open(wc, "a") as f:
        f.write("LOSCFG_BASE_CORE_SWTMR_LIMIT=10\n")
    e2 = dict(os.environ); e2.update(KENV); e2["KCONFIG_CONFIG"] = wc
    r = subprocess.run(["genconfig", "--config-out", f"{OUT}/itp007_gen.config", "--header-path", f"{OUT}/itp007_config.h"],
                       cwd=KLM, env=e2, capture_output=True, text=True)
    gc = open(f"{OUT}/itp007_gen.config").read()
    gh = open(f"{OUT}/itp007_config.h").read()
    g10 = "LOSCFG_BASE_CORE_SWTMR_LIMIT=10" in gc
    h10 = re.search(r"define LOSCFG_BASE_CORE_SWTMR_LIMIT 10\b", gh) is not None
    rc, out = pty_make("savemenuconfig", os.path.abspath(wc))
    k = kload(wc)
    lim = ival(k, "BASE_CORE_SWTMR_LIMIT")
    txt = open(wc).read()
    checks = [('genconfig explicit value lands in config', "SWTMR_LIMIT=10", "10" if g10 else 'other', g10),
              ('genconfig explicit value lands in the header', "=10", "10" if h10 else 'other', h10),
              ('savemenuconfig rerun', "rc=0", f"rc={rc}", rc == 0),
              ('managed clears the explicit line and falls back to 16', 'falls back to 16 with no explicit line', f"value={lim}, explicit lines{'none' if 'SWTMR_LIMIT=' not in txt else 'yes'}",
               lim == "16" and "LOSCFG_BASE_CORE_SWTMR_LIMIT=" not in txt)]
    record("ItPreset007", checks)


def it_preset_007():
    test_add_case("ItPreset007", test_case, TEST_LOS, TEST_FN_BUILDTOOL_RAMPRESET, TEST_LEVEL0, TEST_FUNCTION)
