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
'ItStackusage004: indirect-call completion from config.ini (W4, D6/D7 idempotence).'
import hashlib
import os
import shutil

from os_test import (FX, TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, funcs,
                     load_json, mk, record, run, test_add_case)


def test_case():
    d = mk("ItStackusage004")
    shutil.rmtree(f"{d}/out", ignore_errors=True)
    shutil.rmtree(f"{d}/cfg", ignore_errors=True)
    r1 = run(["--asm", f"{FX}/arm_syn.asm", "-j"])
    cfg = f"{d}/cfg/config.ini"
    body = open(cfg).read() if os.path.isfile(cfg) else ""
    ok_stub = "Miss_funcptr:<FuncG>:0x484" in body and "Miss_funcptr:<FuncH>:0x604" in body
    body = body.replace("Remarks_here:<FuncG>:0x484\n", "Remarks_here:<FuncG>:0x484:FuncB\n")
    body = body.replace("Remarks_here:<FuncH>:0x604\n", "Remarks_here:<FuncH>:0x604:dup\n")
    open(cfg, "w").write(body)
    r2 = run(["--asm", f"{FX}/arm_syn.asm", "-j"])
    m = funcs(load_json(d)) if r2.returncode == 0 else {}
    md5_1 = hashlib.md5(open(cfg, "rb").read()).hexdigest()
    run(["--asm", f"{FX}/arm_syn.asm", "-j"])
    md5_2 = hashlib.md5(open(cfg, "rb").read()).hexdigest()
    checks = [('first run: empty stubs come in pairs', '2 pairs', 'present' if ok_stub else 'none', ok_stub),
              ('warnings cleared after completion', "0", str(r2.stdout.count("Miss_funcptr")),
               r2.stdout.count("Miss_funcptr") == 0),
              ("FuncG Max=24(8+16)", "24", str(m.get("FuncG", [{}])[0].get("MaxCost")),
               m.get("FuncG", [{}])[0].get("MaxCost") == 24),
              ("FuncH Max=28(4+max(8,24))", "28", str(m.get("FuncH", [{}])[0].get("MaxCost")),
               m.get("FuncH", [{}])[0].get("MaxCost") == 28),
              ('same-name instances fully expanded', "['0x700', '0x800']",
               str(sorted(m.get("FuncH", [{}])[0].get("Called", []))),
               sorted(m.get("FuncH", [{}])[0].get("Called", [])) == ["0x700", "0x800"]),
              ('config md5 idempotent', 'consistent', 'consistent' if md5_1 == md5_2 else 'drift', md5_1 == md5_2)]
    record("ItStackusage004", checks)


def it_stackusage_004():
    test_add_case("ItStackusage004", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
