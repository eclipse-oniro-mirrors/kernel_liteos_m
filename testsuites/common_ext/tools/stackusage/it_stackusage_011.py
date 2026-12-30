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
'ItStackusage011: full run and determinism on a real emulator image (W10; values follow the current baseline).'
import hashlib

from os_test import (QASM, TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     have_real_images, load_json, mk, record, run, skip, test_add_case)


def test_case():
    if not have_real_images():
        skip("ItStackusage011", 'missing artifacts/qemu_baseline/OHOS_Image.asm (run the board stage first)')
        return
    d = mk("ItStackusage011")
    r = run(["--asm", QASM, "-j"])
    ok_rc = r.returncode == 0
    j = load_json(d) if ok_rc else {}
    md5_1 = hashlib.md5(open(f"{d}/out/funcstack.json", "rb").read()).hexdigest()
    run(["--asm", QASM, "-j"])
    md5_2 = hashlib.md5(open(f"{d}/out/funcstack.json", "rb").read()).hexdigest()
    top = max((v for k, v in j.items() if k != "Interrupt"),
              key=lambda v: v["MaxCost"], default={})
    checks = [("rc=0", "0", str(r.returncode), ok_rc),
              ('statistics line', "total num = 6477", 'present' if "total num = 6477" in r.stdout else str(r.stdout.strip().splitlines()[-1] if r.stdout else ""),
               "total num = 6477" in r.stdout),
              ("uncalled", "3529", 'present' if "uncalled function count = 3529" in r.stdout else 'none',
               "uncalled function count = 3529" in r.stdout),
              ("TOP1 testOsMemMemcpy002 Max=6128", "testOsMemMemcpy002/6128",
               f"{top.get('FuncName')}/{top.get('MaxCost')}",
               top.get("FuncName") == "testOsMemMemcpy002" and top.get("MaxCost") == 6128),
              ('rerun byte-identical (D12)', 'consistent', 'consistent' if md5_1 == md5_2 else 'drift', md5_1 == md5_2)]
    open(f"{d}/raw.txt", "w").write(r.stdout + r.stderr)
    record("ItStackusage011", checks)


def it_stackusage_011():
    test_add_case("ItStackusage011", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
