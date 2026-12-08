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
"""stackusage 模块共享测试设施 (ICUNIT osTest.h/osTest.c 载体的 python 镜像).

供 it_stackusage_nnn.py 用例文件与套件 it_stackusage.py 统一引用:
from os_test import *   (等效 ICUNIT 用例的 #include "osTest.h")

iCunit 镜像 (对齐 testsuites/include/iCunit.h + src/iCunit.c):
  - test_add_case(name, casefunc, layer, module, level, type)   用例自注册
  - icunit_run()   逐用例计时执行, 板端同款 [Passed]/[Failed]/[SlowCase] 输出
  - Case Cost Time TOP 10 耗时排行, 每用例耗时在日志中可搜索
  - 失败行格式: [Failed]-<name>-<layer>-<module>-<level>-<type>-[Errline: N RetCode:0xM]
    (Errline = 用例内 record() 调用行号; RetCode = 首个失败检查项序号; 异常 = 0x0EF00001)

前置(真实镜像类用例):  artifacts/qemu_baseline + artifacts/ws63_baseline
       (板级阶段归档); 合成样本随仓 fx/。缺失时用例记 [Skipped], 不计 FAIL。
"""
import json
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../../../../../.."))
KLM = f"{ROOT}/kernel/liteos_m"
SU = f"{KLM}/tools/stackusage"
TOOL = f"{SU}/stackusage.py"
FX = f"{HERE}/fx"
RUN = f"{ROOT}/testresult"
OUT = f"{RUN}/stackusage"
QASM = f"{RUN}/artifacts/qemu_baseline/OHOS_Image.asm"
WASM = f"{RUN}/artifacts/ws63_baseline/ws63_disasm.asm"
CUR = OUT

# ---- iCunit 镜像常量 (对应 icunit_layer_def.h / icunit_module_def.h / icunit_level_def.h / icunit_type_def.h) ----
TEST_LOS = "TEST_LOS"
TEST_FN_TESTTOOL_STACKUSAGE = "TEST_FN_TESTTOOL_STACKUSAGE"
TEST_LEVEL0 = "TEST_LEVEL0"
TEST_FUNCTION = "TEST_FUNCTION"
ICUNIT_SUCCESS = 0x00000000
ICUNIT_CASE_EXC = 0x0EF00001
ICUNIT_CASE_TIME_TOP_N = 10
ICUNIT_CASE_TIME_SLOW_US = 1000000
ICUNIT_FAIL_LOG_MAX = 50

ICUNIT_CASE_ARRAY = []   # 镜像 iCunit_CaseArray: (name, func, layer, module, level, type)
_RESULTS = {}            # name -> True(过)/False(败)/None(skip)
_ERRINFO = {}            # name -> (errLine, retCode)
_SKIPINFO = {}           # name -> skip 原因
_TIME_TOP = []           # [(costUs, name)] 镜像 g_caseTimeTop


def log(m):
    print(m, flush=True)


def have_real_images():
    return os.path.isfile(QASM) and os.path.isfile(WASM)


def run(args, cwd=None, env=None, timeout=600):
    e = dict(os.environ)
    if env: e.update(env)
    return subprocess.run([sys.executable, TOOL] + args, capture_output=True, text=True,
                          env=e, timeout=timeout, cwd=cwd or CUR)


def mk(case):
    global CUR
    d = f"{OUT}/{case}"
    os.makedirs(d, exist_ok=True)
    CUR = d
    return d


def load_json(workdir):
    return json.load(open(f"{workdir}/out/funcstack.json"))


def funcs(d):
    m = {}
    for v in d.values():
        m.setdefault(v["FuncName"], []).append(v)
    return m


def icunit_add_case(name, casefunc, testcase_layer, testcase_module, testcase_level, testcase_type):
    ICUNIT_CASE_ARRAY.append((name, casefunc, testcase_layer, testcase_module, testcase_level, testcase_type))
    return ICUNIT_SUCCESS


def test_add_case(name, casefunc, testcase_layer, testcase_module, testcase_level, testcase_type):
    """镜像 iCunit.h TEST_ADD_CASE: 用例自注册, 由 icunit_run 统一执行."""
    uw_ret = icunit_add_case(name, casefunc, testcase_layer, testcase_module, testcase_level, testcase_type)
    assert uw_ret == ICUNIT_SUCCESS, uw_ret


def _module_num(module):
    """镜像 icunit_module_def.h 枚举序(Executed Model_Num 口径), 失败回退 -1."""
    try:
        src = open(f"{KLM}/testsuites/include/icunit_module_def.h").read()
        return re.findall(r"ICUNIT_MOD\((\w+)\)", src).index(module)
    except Exception:
        return -1


def record(case, checks):
    d = f"{OUT}/{case}"
    os.makedirs(d, exist_ok=True)
    lines = [f"# {case} replay result", "", "| 检查项 | 预期 | 实际 | 判定 |", "|---|---|---|---|"]
    allok = True
    for name, exp, act, ok in checks:
        lines.append(f"| {name} | {exp} | {act} | {'PASS' if ok else 'FAIL'} |")
        allok = allok and ok
    lines.append(f"\n结论: {'符合预期' if allok else '存在偏差(见上行)'}")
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
    open(f"{d}/result.md", "w").write(f"# {case} replay result\n\n结论: SKIP ({reason})\n")


def icunit_run(only=None):
    """镜像 ICunitRunF + ICunitPrintReport: 板端同款逐用例输出与耗时排行, 返回失败数."""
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
