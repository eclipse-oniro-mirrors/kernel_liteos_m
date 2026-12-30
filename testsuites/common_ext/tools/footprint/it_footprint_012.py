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
'ItFootprint012: config-driven gating matrix (D26 config/binary mismatch warning).'
import json
import re

from os_test import (OUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, mk,
                     record, run, test_add_case)


def test_case():
    d = mk("ItFootprint012")
    full = f"{OUT}/fx/full.config"
    inj = f"{OUT}/it010/sizeof_inject.json"
    r0 = run(["--map", f"{OUT}/fx/plain/OHOS_Image.map", "--config", full, "--sizeof-table", inj,
              "--output", f"{d}/base"], env={"PATH": "/nonexistent"})
    t0 = json.load(open(f"{d}/base/summary.json"))["totals"]["dyn"]
    variants = [('QUEUE off', "LOSCFG_BASE_IPC_QUEUE", "n"), ("QUEUE_LIMIT 8", "LOSCFG_BASE_IPC_QUEUE_LIMIT", "8"),
                ("SEM_LIMIT 16", "LOSCFG_BASE_IPC_SEM_LIMIT", "16"), ('DEBUG_MUX completed', "LOSCFG_DEBUG_MUTEX", "y")]
    checks = [('baseline rc', "0", str(r0.returncode), r0.returncode == 0)]
    txt = open(full).read()
    for name, sym, val in variants:
        v = txt
        v = re.sub(rf"^({sym})=.*$", lambda m: f"{sym}={val}" if val != "n" else f"# {sym} is not set",
                   v, flags=re.M)
        if val == "n" and f"# {sym} is not set" not in v:
            v += f"\n# {sym} is not set\n"
        p = f"{d}/{sym}.config"
        open(p, "w").write(v)
        r = run(["--map", f"{OUT}/fx/plain/OHOS_Image.map", "--config", p, "--sizeof-table", inj,
                 "--output", f"{d}/{sym}"], env={"PATH": "/nonexistent"})
        t = json.load(open(f"{d}/{sym}/summary.json"))["totals"]["dyn"]
        if name == 'DEBUG_MUX completed':
            rpt = open(f"{d}/{sym}/report.md").read()
            warn = ('warning' in rpt) or ("warn" in rpt.lower()) or ('mismatch' in rpt)
            checks.append((f"{name}(D26 config/binary mismatch)", 'gate passed but the map has no companion symbol: counted as 0 with a warning',
                           f"{t0}→{t} (+{t-t0}), warning{'present' if warn else 'missing'}", t == t0 and warn))
        else:
            checks.append((f"{name} dyn changed", 'changed (left the list / shrank)', f"{t0}→{t} ({t-t0:+d})", t != t0))
    record("ItFootprint012", checks)


def it_footprint_012():
    test_add_case("ItFootprint012", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
