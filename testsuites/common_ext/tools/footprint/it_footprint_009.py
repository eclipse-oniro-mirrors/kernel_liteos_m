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
'ItFootprint009: negative CLI cases.'
import os

from os_test import (ARMCC, OUT, QOUT, TEST_FN_TESTTOOL_FOOTPRINT, TEST_FUNCTION, TEST_LEVEL0,
                     TEST_LOS, mk, record, run, test_add_case)


def test_case():
    d = mk("ItFootprint009")
    fx = f"{OUT}/fx"
    cases = [
        ('no required argument', [], 2, None),
        ('--out together with --map', ["--out", QOUT, "--map", f"{fx}/plain/OHOS_Image.map"], 2, None),
        ('--map without --config', ["--map", f"{fx}/plain/OHOS_Image.map"], 1, "--map requires --config"),
        ('--out is a missing directory', ["--out", "/nonexistent_dir"], 1, "not a directory"),
        ('--out has no map directory', ["--out", f"{fx}/empty"], 1, "no *.map found"),
        ('--out has several map directories', ["--out", f"{fx}/twomaps", "--config", f"{fx}/full.config"], 1, "multiple maps"),
        ('--out has a map but no config', ["--out", f"{fx}/noconfig", "--cc", ARMCC], 1, "no config found"),
        ('--map file does not exist', ["--map", "/nonexistent.map", "--config", f"{fx}/full.config"], 1, "map not found"),
        ('--out and --config files do not exist', ["--out", QOUT, "--config", "/nonexistent.config"], 1, "config not found"),
    ]
    checks = []
    for name, args, expc, msg in cases:
        r = run(args, env={"PATH": os.environ["PATH"]}, timeout=120)
        out = r.stdout + r.stderr
        ok = r.returncode == expc and (msg is None or msg in out)
        checks.append((name, f"rc={expc}" + (f" reports {msg}" if msg else ""),
                       f"rc={r.returncode}", ok))
    record("ItFootprint009", checks)


def it_footprint_009():
    test_add_case("ItFootprint009", test_case, TEST_LOS, TEST_FN_TESTTOOL_FOOTPRINT, TEST_LEVEL0, TEST_FUNCTION)
