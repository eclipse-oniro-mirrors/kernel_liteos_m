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
'ItStackusage002: ARM synthetic anchor family (W2, D1/D2/D3/D9 and frame computation).'
from os_test import (FX, TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, funcs,
                     load_json, mk, record, run, test_add_case)


def test_case():
    d = mk("ItStackusage002")
    r = run(["--asm", f"{FX}/arm_syn.asm", "-j"])
    ok_rc = r.returncode == 0
    j = load_json(d) if ok_rc else {}
    m = funcs(j)
    exp = {"FuncA": (36, 52, False), "FuncB": (16, 16, False), "FuncC": (20, 100, False),
           "FuncD": (100, 100, False), "FuncE": (40, 40, False), "FuncF": (4, 4, False),
           "FuncR": (12, 12, True), "FuncG": (8, 8, False), "FuncH": (4, 4, False)}
    checks = [("rc=0", "0", str(r.returncode), ok_rc),
              ('architecture detection', "arm", "arm" if "Architecture: arm" in r.stderr else 'other',
               "Architecture: arm" in r.stderr)]
    for n_, (lc, mc, rec) in exp.items():
        got = (m[n_][0]["LocalCost"], m[n_][0]["MaxCost"], m[n_][0]["IsRec"]) if n_ in m else None
        checks.append((n_, f"{lc}/{mc}/IsRec={rec}", f"{got}", got == (lc, mc, rec)))
    dup = sorted(e["MaxCost"] for e in m.get("dup", []))
    checks.append(('dup with two instances', "[8, 24]", str(dup), dup == [8, 24]))
    checks.append(('JSON with 10 fields', "10", str(len(j["0x100"]) if j else 0),
                   bool(j) and sorted(j["0x100"]) == sorted(
                       ["FuncName", "FuncAddr", "LocalCost", "MaxCost", "Called",
                        "Location", "IsCalled", "IsRec", "Depth", "PtrVarName"])))
    checks.append(('Miss_funcptr warning', '2 sites', f"{r.stdout.count('Miss_funcptr')}",
                   r.stdout.count("Miss_funcptr") == 2))
    checks.append(('cycle-path warning', "M->N->M", 'present' if "<FuncM> -> <FuncN> -> <FuncM>" in r.stdout else 'none',
                   "<FuncM> -> <FuncN> -> <FuncM>" in r.stdout))
    checks.append(('statistics total=16', "16", r.stdout.strip().splitlines()[-1] if r.stdout else "",
                   "total num = 16" in r.stdout))
    open(f"{d}/raw.txt", "w").write(r.stdout + r.stderr)
    record("ItStackusage002", checks)


def it_stackusage_002():
    test_add_case("ItStackusage002", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
