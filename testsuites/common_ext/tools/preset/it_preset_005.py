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
'ItPreset005: negative allnoconfig/savemenuconfig scenarios (2001, FT-03 negatives plus S2/S4/S6).'
import os
import re
import subprocess

from os_test import (KLM, OUT, QEMU_VENDOR, TEST_FN_BUILDTOOL_RAMPRESET, TEST_FUNCTION,
                     TEST_LEVEL0, TEST_LOS, mkcase, record, sh, test_add_case)


def test_case():
    d = mkcase("ItPreset005")
    np = f"{OUT}/no_platform.config"
    txt = re.sub(r"^LOSCFG_PLATFORM_.*=y.*$", "", open(QEMU_VENDOR).read(), flags=re.M)
    open(np, "w").write(txt)
    r = sh(["make", "-C", KLM, "allnoconfig", f"CONFIG={np}"])
    e2 = {k: v for k, v in os.environ.items() if k != "KCONFIG_ALLCONFIG"}
    e2.update({"CONFIG_": "LOSCFG_", "srctree": KLM, "KCONFIG_ALLCONFIG": np})
    r_dir = subprocess.run(["python3", f"{KLM}/tools/allnoconfig.py"], cwd=KLM, env=e2, capture_output=True, text=True)
    checks = [('S2 allnoconfig without a platform config (wrapped in make)', 'reports no LOSCFG_PLATFORM_*=y found',
               f"rc={r.returncode}, msg={'yes' if 'no LOSCFG_PLATFORM_' in r.stderr else 'none'}",
               "no LOSCFG_PLATFORM_" in r.stderr),
              ('S2 direct call of allnoconfig.py', "rc=1", f"rc={r_dir.returncode}", r_dir.returncode == 1)]
    r2 = sh(["make", "-C", KLM, "allnoconfig", "CONFIG=/nonexistent/x.config"])
    checks.append(('S4 allnoconfig on a missing path', 'reports no vendor config (make rc=2)',
                   f"rc={r2.returncode}, msg={'yes' if 'no vendor config' in (r2.stdout + r2.stderr) else 'none'}",
                   r2.returncode == 2 and "no vendor config" in (r2.stdout + r2.stderr)))
    r3 = sh(["make", "-C", KLM, "savemenuconfig", "CONFIG=/nonexistent/x.config"])
    silent = "no vendor config" not in (r3.stdout + r3.stderr)
    checks.append(('S4 savemenuconfig on a missing path (defect 10)', 'silent short circuit: an error without a message',
                   f"rc={r3.returncode}, message={'none (silent)' if silent else 'yes'}",
                   r3.returncode == 2 and silent))
    e3 = {k: v for k, v in os.environ.items() if k != "KCONFIG_ALLCONFIG"}
    e3.update({"CONFIG_": "LOSCFG_", "srctree": KLM})
    r4 = subprocess.run(["python3", f"{KLM}/tools/allnoconfig.py"], cwd=KLM, env=e3, capture_output=True, text=True)
    checks.append(('S6 without KCONFIG_ALLCONFIG', 'rc=1 reporting KCONFIG_ALLCONFIG must point',
                   f"rc={r4.returncode}, err={r4.stderr.strip()[:60]}",
                   r4.returncode == 1 and "KCONFIG_ALLCONFIG must point" in r4.stderr))
    record("ItPreset005", checks)


def it_preset_005():
    test_add_case("ItPreset005", test_case, TEST_LOS, TEST_FN_BUILDTOOL_RAMPRESET, TEST_LEVEL0, TEST_FUNCTION)
