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
'ItStackusage001: infrastructure and structure (W0).'
import os
import sys

from os_test import (SU, TEST_FN_TESTTOOL_STACKUSAGE, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, funcs,
                     record, test_add_case)


def test_case():
    checks = []
    for rel in ("stackusage.py", "src/asm_common.py", "src/arm_read_asm.py",
                "src/riscv_read_asm.py", "README.md", "README_zh.md"):
        checks.append((f"tools/stackusage/{rel}", 'present', 'present' if os.path.isfile(f"{SU}/{rel}") else 'missing',
                       os.path.isfile(f"{SU}/{rel}")))
    n = len(funcs({"x": {}})) if False else 0
    import glob
    py = glob.glob(f"{SU}/src/*.py") + [f"{SU}/stackusage.py"]
    import subprocess as sp
    r = sp.run([sys.executable, "-c",
                "import ast,sys\n"
                "mods=set()\n"
                "for p in sys.argv[1:]:\n"
                "    for nd in ast.walk(ast.parse(open(p).read())):\n"
                "        if isinstance(nd, ast.Import): mods|={a.name.split('.')[0] for a in nd.names}\n"
                "        elif isinstance(nd, ast.ImportFrom) and nd.module: mods.add(nd.module.split('.')[0])\n"
                "print('\\n'.join(sorted(mods)))"] + py,
               capture_output=True, text=True)
    import sys as _s
    stdlib = set(getattr(_s, "stdlib_module_names", ())) | {"ast", "sys"}
    bad = [m for m in r.stdout.split() if m not in stdlib and m not in
           ("asm_common", "arm_read_asm", "riscv_read_asm", "src")]
    checks.append(('zero third-party dependencies (AST audit)', 'standard library plus own modules only', f"out-of-scope modules: {bad or 'none'}", not bad))
    record("ItStackusage001", checks)


def it_stackusage_001():
    test_add_case("ItStackusage001", test_case, TEST_LOS, TEST_FN_TESTTOOL_STACKUSAGE, TEST_LEVEL0, TEST_FUNCTION)
