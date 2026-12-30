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
'ItStackusage008: -m 1/2 source location (W7; the warning format is the registered S003 status).'
import shutil

from os_test import (FX, TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS,
                     load_json, mk, record, run, test_add_case)


def test_case():
    d = mk("ItStackusage008")
    r1 = run(["--asm", f"{FX}/arm_line.asm", "-m", "1", "-j"])
    j1 = load_json(d) if r1.returncode == 0 else {}
    shutil.rmtree(f"{d}/out", ignore_errors=True)
    r2 = run(["--asm", f"{FX}/arm_line.asm", "-m", "2", "-j"])
    j2 = load_json(d) if r2.returncode == 0 else {}
    checks = [("-m 1 rc=0", "0", str(r1.returncode), r1.returncode == 0),
              ('-m 1 warnings carry the source line (los_demo.c:11, space separated; S003 status)', 'present',
               'present' if "Miss_funcptr:<FuncG>:los_demo.c 11" in r1.stdout + r1.stderr else 'none',
               "Miss_funcptr:<FuncG>:los_demo.c 11" in r1.stdout + r1.stderr),
              ('-m 1 JSON Location enabled', "los_demo.c:10",
               str(j1.get("0x480", {}).get("Location")),
               j1.get("0x480", {}).get("Location") == "los_demo.c:10"),
              ('-m 2 PtrVarName hit', "['pfnTask']", str(j2.get("0x480", {}).get("PtrVarName")),
               j2.get("0x480", {}).get("PtrVarName") == ["pfnTask"]),
              ("-m 2 FuncB Location", "los_demo.c:20", str(j2.get("0x180", {}).get("Location")),
               j2.get("0x180", {}).get("Location") == "los_demo.c:20")]
    record("ItStackusage008", checks)


def it_stackusage_008():
    test_add_case("ItStackusage008", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
