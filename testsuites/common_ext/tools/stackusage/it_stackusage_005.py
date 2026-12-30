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
'ItStackusage005: Ignore_function skips the whole function (W5).'
from os_test import (FX, TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, funcs,
                     load_json, mk, record, run, test_add_case)


def test_case():
    d = mk("ItStackusage005")
    open(f"{d}/my.ini", "w").write("Ignore_function: FuncB\n")
    r = run(["--asm", f"{FX}/arm_syn.asm", "-j", "--config", f"{d}/my.ini"])
    m = funcs(load_json(d)) if r.returncode == 0 else {}
    checks = [("rc=0", "0", str(r.returncode), r.returncode == 0),
              ('FuncB frame and out-edges cleared', "0/0",
               f"{m.get('FuncB', [{}])[0].get('LocalCost')}/{m.get('FuncB', [{}])[0].get('MaxCost')}",
               (m.get("FuncB", [{}])[0].get("LocalCost"), m.get("FuncB", [{}])[0].get("MaxCost")) == (0, 0)),
              ("FuncA Max=36(36+0)", "36", str(m.get("FuncA", [{}])[0].get("MaxCost")),
               m.get("FuncA", [{}])[0].get("MaxCost") == 36)]
    record("ItStackusage005", checks)


def it_stackusage_005():
    test_add_case("ItStackusage005", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
