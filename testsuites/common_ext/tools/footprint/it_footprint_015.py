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
'ItFootprint015: the four config-discovery branches in --out mode (F1-F4).'
import json
import os
import shutil

from os_test import (OUT, QOUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     mk, record, run, test_add_case)


def test_case():
    d = mk("ItFootprint015")
    fx = f"{OUT}/fx"
    inj = f"{OUT}/it010/sizeof_inject.json"
    r1 = run(["--out", QOUT, "--config", f"{fx}/full.config", "--sizeof-table", inj, "--output", f"{d}/f1"],
             env={"PATH": "/nonexistent"})
    j1 = json.load(open(f"{d}/f1/summary.json"))["inputs"]
    ok1 = r1.returncode == 0 and "full.config" in j1.get("config", "") and "auto-converted" not in json.dumps(j1)
    d2 = f"{d}/topcfg"
    os.makedirs(d2, exist_ok=True)
    shutil.copy(f"{QOUT}/OHOS_Image.map", d2)
    shutil.copy(f"{QOUT}/toolchain.ninja", d2)
    shutil.copy(f"{fx}/full.config", f"{d2}/.config")
    r2 = run(["--out", d2, "--sizeof-table", inj, "--output", f"{d}/f2"], env={"PATH": "/nonexistent"})
    j2 = json.load(open(f"{d}/f2/summary.json"))["inputs"]
    ok2 = r2.returncode == 0 and ".config" in j2.get("config", "")
    d3 = f"{d}/subcfg/sub"
    os.makedirs(d3, exist_ok=True)
    shutil.copy(f"{QOUT}/OHOS_Image.map", d3)
    shutil.copy(f"{QOUT}/toolchain.ninja", d3)
    shutil.copy(f"{fx}/full.config", f"{d3}/.config")
    r3 = run(["--out", f"{d}/subcfg", "--sizeof-table", inj, "--output", f"{d}/f3"], env={"PATH": "/nonexistent"})
    j3 = json.load(open(f"{d}/f3/summary.json"))["inputs"]
    ok3 = r3.returncode == 0 and ".config" in j3.get("config", "")
    d4 = f"{d}/multicfg/a"
    d5 = f"{d}/multicfg/b"
    os.makedirs(d4, exist_ok=True)
    os.makedirs(d5, exist_ok=True)
    shutil.copy(f"{QOUT}/OHOS_Image.map", d4)
    shutil.copy(f"{QOUT}/toolchain.ninja", d4)
    shutil.copy(f"{fx}/full.config", f"{d4}/.config")
    shutil.copy(f"{fx}/full.config", f"{d5}/.config")
    r4 = run(["--out", f"{d}/multicfg", "--sizeof-table", inj, "--output", f"{d}/f4"], env={"PATH": "/nonexistent"})
    ok4 = r4.returncode == 1 and "multiple .config found" in (r4.stdout + r4.stderr)
    checks = [('F1 explicit --config', 'hit and not auto-converted', f"rc={r1.returncode}", ok1),
              ('F2 top-level .config first', 'hit', f"rc={r2.returncode}", ok2),
              ('F3 single recursive .config', 'hit', f"rc={r3.returncode}", ok3),
              ('F4 multiple .config', 'rc=1 reporting multiple .config found', f"rc={r4.returncode}", ok4)]
    record("ItFootprint015", checks)


def it_footprint_015():
    test_add_case("ItFootprint015", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
