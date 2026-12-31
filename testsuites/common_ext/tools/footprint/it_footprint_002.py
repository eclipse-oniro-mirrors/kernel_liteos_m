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
'ItFootprint002: fail-closed behaviour without a toolchain (incl. F0001).'
from os_test import (OUT, QOUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     mk, record, run, test_add_case)


def test_case():
    d = mk("ItFootprint002")
    r = run(["--map", f"{OUT}/fx/plain/OHOS_Image.map", "--config", f"{OUT}/fx/full.config"],
            env={"PATH": "/nonexistent"})
    ok1 = r.returncode == 1 and "toolchain not found" in (r.stdout + r.stderr)
    checks = [('empty PATH with --map and --config', 'rc=1 reporting toolchain not found (with the --cc hint)',
               f"rc={r.returncode}", ok1)]
    r2 = run(["--out", QOUT, "--cc", "/nonexistent_cc", "--output", f"{d}/r2"])
    ok2 = r2.returncode == 1 and "Traceback" in r2.stderr and "FileNotFoundError" in r2.stderr
    checks.append(('--cc names a missing file (defect F0001)', 'rc=1 with a bare FileNotFoundError traceback', f"rc={r2.returncode}", ok2))
    open(f"{d}/raw.txt", "w").write(r.stdout + r.stderr + "\n=====\n" + r2.stdout + r2.stderr)
    record("ItFootprint002", checks)


def it_footprint_002():
    test_add_case("ItFootprint002", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
