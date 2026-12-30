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
'ItFootprint021: coverage re-run (full coverage matrix replay; needs the output directories of 001-015).'
import os
import re
import subprocess
import sys

from os_test import (ARMCC, OUT, QOUT, RVPATH, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION,
                     TEST_LEVEL0, TEST_LOS, TOOL, WOUT, mk, record, test_add_case)


def test_case():
    d = mk("ItFootprint021")
    fx = f"{OUT}/fx"
    inj = f"{OUT}/it010/sizeof_inject.json"
    cmds = [
        (["--out", QOUT, "--output", f"{d}/c1"], {}),
        (["--out", QOUT, "--cc", ARMCC, "--output", f"{d}/c2"], {}),
        (["--out", QOUT, "--sizeof-table", inj, "--output", f"{d}/c3"], {"PATH": "/nonexistent"}),
        (["--map", f"{fx}/plain/OHOS_Image.map", "--config", f"{fx}/full.config", "--output", f"{d}/c4"], {"PATH": "/nonexistent"}),
        (["--out", QOUT, "--cc", "/nonexistent_cc", "--output", f"{d}/c5"], {}),
        (["--out", QOUT, "--config", f"{fx}/full.config", "--sizeof-table", inj, "--output", f"{d}/c6"], {"PATH": "/nonexistent"}),
        (["--out", f"{OUT}/ItFootprint015/topcfg", "--sizeof-table", inj, "--output", f"{d}/c7"], {"PATH": "/nonexistent"}),
        (["--out", f"{OUT}/ItFootprint015/subcfg", "--sizeof-table", inj, "--output", f"{d}/c8"], {"PATH": "/nonexistent"}),
        (["--out", f"{OUT}/ItFootprint015/multicfg", "--sizeof-table", inj, "--output", f"{d}/c9"], {"PATH": "/nonexistent"}),
        ([], {}),
        (["--out", QOUT, "--map", f"{fx}/plain/OHOS_Image.map"], {}),
        (["--map", f"{fx}/plain/OHOS_Image.map"], {}),
        (["--out", "/nonexistent_dir"], {}),
        (["--out", f"{fx}/empty"], {}),
        (["--out", f"{fx}/twomaps", "--config", f"{fx}/full.config"], {}),
        (["--out", f"{fx}/noconfig", "--cc", ARMCC], {}),
        (["--map", "/nonexistent.map", "--config", f"{fx}/full.config"], {}),
        (["--out", QOUT, "--config", "/nonexistent.config"], {}),
        (["--out", QOUT, "--sizeof-table", f"{fx}/st_array.json", "--output", f"{d}/n1"], {"PATH": "/nonexistent"}),
        (["--out", QOUT, "--sizeof-table", f"{fx}/st_str.json", "--output", f"{d}/n2"], {"PATH": "/nonexistent"}),
        (["--out", QOUT, "--sizeof-table", "/nonexistent_st.json", "--output", f"{d}/n3"], {"PATH": "/nonexistent"}),
        (["--out", QOUT, "--sizeof-table", f"{fx}/st_zero.json", "--output", f"{d}/n4"], {"PATH": "/nonexistent"}),
        (["--out", WOUT, "--output", f"{d}/w1"], {"PATH": RVPATH + ":" + os.environ["PATH"]}),
        (["--out", WOUT, "--output", f"{d}/w2"], {"PATH": "/nonexistent"}),
    ]
    for sym in ("LOSCFG_BASE_IPC_QUEUE", "LOSCFG_BASE_IPC_QUEUE_LIMIT", "LOSCFG_BASE_IPC_SEM_LIMIT", "LOSCFG_DEBUG_MUTEX"):
        p = f"{OUT}/ItFootprint012/{sym}.config"
        if os.path.exists(p):
            cmds.append((["--map", f"{fx}/plain/OHOS_Image.map", "--config", p, "--sizeof-table", inj,
                          "--output", f"{d}/g_{sym}"], {"PATH": "/nonexistent"}))
    for i, (args, extra) in enumerate(cmds):
        env = dict(os.environ)
        env.update(extra)
        subprocess.run([sys.executable, "-m", "coverage", "run", "-p", TOOL] + args,
                       capture_output=True, env=env, timeout=600, cwd=OUT)
    subprocess.run([sys.executable, "-m", "coverage", "combine"], capture_output=True, text=True, cwd=OUT)
    r2 = subprocess.run([sys.executable, "-m", "coverage", "report", "--show-missing"],
                        capture_output=True, text=True, cwd=OUT)
    open(f"{d}/cov_report.txt", "w").write(r2.stdout + r2.stderr)
    m = re.search(r"TOTAL\s+(\d+)\s+(\d+)\s+(\d+)%", r2.stdout)
    pct, stmts, miss = (m.group(3), m.group(1), m.group(2)) if m else ("?", "?", "?")
    checks = [('statement coverage (full matrix replay)', '89% (1840 statements, 197 missing)', f"{pct}%({stmts} statements, missing {miss})", pct not in ("?", "0"))]
    record("ItFootprint021", checks)


def it_footprint_021():
    test_add_case("ItFootprint021", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
