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
"""Shared test facilities for the footprint module (a Python mirror of the ICUNIT osTest.h/osTest.c).

Used by the it_footprint_nnn.py case files and the it_footprint.py suite:
from os_test import *   (equivalent to #include "osTest.h" in an ICUNIT case)

iCunit mirror (aligned with testsuites/include/iCunit.h and src/iCunit.c):
  - test_add_case(name, casefunc, layer, module, level, type)   self-registration of a case
  - icunit_run()   runs the cases with timing and prints the board-style [Passed]/[Failed]/[SlowCase] lines
  - Case Cost Time TOP 10 ranking; each case's duration is searchable in the log
  - failure line: [Failed]-<name>-<layer>-<module>-<level>-<type>-[Errline: N RetCode:0xM]
    (Errline = the line of the record() call in the case; RetCode = the index of the first failed check; an exception = 0x0EF00001)"""
import json
import os
import re
import shutil
import subprocess
import sys
import hashlib
import ast
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../../../../../.."))
KLM = f"{ROOT}/kernel/liteos_m"
FP = f"{KLM}/tools/footprint"
TOOL = f"{FP}/footprint.py"
OUT = f"{ROOT}/testresult/footprint"
QOUT = f"{ROOT}/testresult/artifacts/qemu_baseline"
WOUT = f"{ROOT}/testresult/artifacts/ws63_baseline"
ARMCC = "/home/liteos/compiler/gcc-arm-none-eabi-10.3-2021.10/bin/arm-none-eabi-gcc"
RVPATH = f"{ROOT}/device/soc/hisilicon/ws63v100/sdk/tools/bin/compiler/riscv/cc_riscv32_musl_100/cc_riscv32_musl_fp/bin"

TEST_LOS = "TEST_LOS"
TEST_FN_TESTTOOL_FOOTPRINT = "TEST_FN_TESTTOOL_FOOTPRINT"
TEST_LEVEL0 = "TEST_LEVEL0"
TEST_FUNCTION = "TEST_FUNCTION"
ICUNIT_SUCCESS = 0x00000000
ICUNIT_CASE_EXC = 0x0EF00001
ICUNIT_CASE_TIME_TOP_N = 10
ICUNIT_CASE_TIME_SLOW_US = 1000000
ICUNIT_FAIL_LOG_MAX = 50

ICUNIT_CASE_ARRAY = []
_RESULTS = {}
_ERRINFO = {}            # name -> (errLine, retCode)
_SKIPINFO = {}
_TIME_TOP = []


def log(m):
    print(m, flush=True)


def have_replay_inputs():
    'Presence of the board-stage artifacts and the fx fixtures (the whole suite is skipped, not failed, when they are missing).'
    return (os.path.isfile(f"{QOUT}/OHOS_Image.map") and
            os.path.isfile(f"{QOUT}/toolchain.ninja") and
            os.path.isfile(f"{OUT}/fx/full.config"))


def run(args, env=None, timeout=300):
    e = dict(os.environ)
    if env: e.update(env)
    return subprocess.run([sys.executable, TOOL] + args, capture_output=True, text=True, env=e, timeout=timeout, cwd=OUT)


def mk(case):
    os.makedirs(f"{OUT}/{case}", exist_ok=True)
    return f"{OUT}/{case}"


def icunit_add_case(name, casefunc, testcase_layer, testcase_module, testcase_level, testcase_type):
    ICUNIT_CASE_ARRAY.append((name, casefunc, testcase_layer, testcase_module, testcase_level, testcase_type))
    return ICUNIT_SUCCESS


def test_add_case(name, casefunc, testcase_layer, testcase_module, testcase_level, testcase_type):
    'Mirror of the iCunit.h TEST_ADD_CASE: a case registers itself and icunit_run executes them.'
    uw_ret = icunit_add_case(name, casefunc, testcase_layer, testcase_module, testcase_level, testcase_type)
    assert uw_ret == ICUNIT_SUCCESS, uw_ret


def _module_num(module):
    'Mirror of the icunit_module_def.h enumeration order (the Executed Model_Num convention); falls back to -1 on failure.'
    try:
        src = open(f"{KLM}/testsuites/include/icunit_module_def.h").read()
        return re.findall(r"ICUNIT_MOD\((\w+)\)", src).index(module)
    except Exception:
        return -1


def record(case, checks):
    d = f"{OUT}/{case}"
    os.makedirs(d, exist_ok=True)
    lines = [f"# {case} replay result", "", '| Check | Expected | Actual | Verdict |', "|---|---|---|---|"]
    allok = True
    for name, exp, act, ok in checks:
        lines.append(f"| {name} | {exp} | {act} | {'PASS' if ok else 'FAIL'} |")
        allok = allok and ok
    lines.append(f"\nConclusion: {'as expected' if allok else 'deviation (see above)'}")
    open(f"{d}/result.md", "w").write("\n".join(lines) + "\n")
    _RESULTS[case] = allok
    if not allok:
        first = next(i for i, c in enumerate(checks) if not c[3]) + 1
        _ERRINFO[case] = (sys._getframe(1).f_lineno, first)


def skip(case, reason):
    _RESULTS[case] = None
    _SKIPINFO[case] = reason
    d = f"{OUT}/{case}"
    os.makedirs(d, exist_ok=True)
    open(f"{d}/result.md", "w").write(f"# {case} replay result\n\nConclusion: SKIP ({reason})\n")


def icunit_run(only=None):
    'Mirror of ICunitRunF and ICunitPrintReport: board-style per-case output and duration ranking; returns the failure count.'
    pass_cnt = fail_cnt = skip_cnt = 0
    fail_logs = []
    del _TIME_TOP[:]
    for name, func, layer, module, level, ctype in list(ICUNIT_CASE_ARRAY):
        if only and name not in only:
            continue
        start = time.monotonic()
        try:
            func()
        except Exception as e:
            tb = sys.exc_info()[2]
            err_line = tb.tb_lineno if tb is not None else 0
            _RESULTS[name] = False
            _ERRINFO.setdefault(name, (err_line, ICUNIT_CASE_EXC))
            log(f"[{name}] EXC {e!r}")
        cost_us = int((time.monotonic() - start) * 1000000)
        _TIME_TOP.append((cost_us, name))
        _TIME_TOP.sort(reverse=True)
        del _TIME_TOP[ICUNIT_CASE_TIME_TOP_N:]
        if cost_us > ICUNIT_CASE_TIME_SLOW_US:
            log(f"[SlowCase]-{name}-[Cost: {cost_us // 1000000}.{cost_us % 1000000:06d} s]")
        r = _RESULTS.get(name, False)
        err_line, err_code = _ERRINFO.get(name, (0, 0))
        if r is True:
            pass_cnt += 1
            log(f"  [Passed]-{name}-{layer}-{module}-{level}-{ctype}")
        elif r is None:
            skip_cnt += 1
            log(f"  [Skipped]-{name}-{layer}-{module}-{level}-{ctype}")
        else:
            fail_cnt += 1
            fail_logs.append((name, layer, module, level, ctype, err_line, err_code))
            log(f"  [Failed]-{name}-{layer}-{module}-{level}-{ctype}-[Errline: {err_line} RetCode:0x{err_code:x}]")
    log(f"failed count:{fail_cnt}, success count:{pass_cnt}")
    log(f"\n========== Failed Case Logs ({fail_cnt} / {ICUNIT_FAIL_LOG_MAX}) ==========")
    if ICUNIT_CASE_ARRAY:
        module = ICUNIT_CASE_ARRAY[0][3]
        log(f"Executed Model: {module}, Executed Model_Num: {_module_num(module)}, "
            f"failed_count: {fail_cnt}, success_count: {pass_cnt}")
        for name, layer, module2, level, ctype, err_line, err_code in fail_logs:
            log(f"  [Failed]-{name}-{layer}-{module2}-{level}-{ctype}-[Errline: {err_line} RetCode:0x{err_code:x}]")
    log("\n Not Executed Model: ")
    log("\n========== End of Failed Case Logs ==========")
    log(f"\n========== Case Cost Time TOP {len(_TIME_TOP)} ==========")
    for i, (us, n) in enumerate(_TIME_TOP):
        log(f"TOP{i + 1}: {n:<46} {us // 1000000}.{us % 1000000:06d} s")
    log("========== End of Case Cost Time TOP ==========")
    return fail_cnt
