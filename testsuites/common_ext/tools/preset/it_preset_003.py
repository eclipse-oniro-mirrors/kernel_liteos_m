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
"""ItPreset003: consistency of the managed symbol values across the three tiers.

Compared against an inline reference table (the former check_preset_values.py carrier was removed; the semantics are kept: per-config PASS/DEV/FAIL counts plus the registered deviation list).
"""
from os_test import (OUT, TEST_FN_BUILDTOOL_RAMPRESET, TEST_FUNCTION, TEST_LEVEL0, TEST_LOS, kload,
                     mkcase, record, test_add_case, tri)

T72 = [
    ("KERNEL_BACKTRACE", 0, 0, 2), ("KERNEL_CPUP", 0, 0, 2), ("PLATFORM_EXC", 0, 0, 0),
    ("BASE_CORE_TSK_LIMIT", 1, 6, 16), ("BASE_CORE_TSK_MIN_STACK_SIZE", 128, 256, 512),
    ("BASE_CORE_TSK_IDLE_STACK_SIZE", 128, 512, 512), ("BASE_CORE_TSK_SWTMR_STACK_SIZE", 0, 512, 512),
    ("BASE_CORE_SWTMR", 0, 2, 2), ("BASE_CORE_SWTMR_LIMIT", 2, 4, 16), ("BASE_CORE_SWTMR_IN_ISR", 2, 0, 0),
    ("BASE_IPC_EVENT", 0, 2, 2), ("BASE_IPC_SEM", 0, 2, 2), ("BASE_IPC_SEM_LIMIT", 4, 8, 16),
    ("BASE_IPC_MUX", 0, 2, 2), ("BASE_IPC_MUX_LIMIT", None, 8, 16), ("BASE_IPC_QUEUE", 0, 0, 2),
    ("BASE_IPC_QUEUE_LIMIT", None, None, 16),
    ("KERNEL_SIGNAL", 0, 0, 2), ("FS_VFS", 0, 0, 0),
    ("POSIX_THREAD_API", 0, 0, 2), ("POSIX_MALLOC_API", 0, 0, 2),
    ("POSIX_SEM_API", 0, 0, 2), ("POSIX_CLOCK_API", 0, 0, 2),
    ("POSIX_MQUEUE_API", 0, 0, 2), ("POSIX_PIPE_API", 0, 0, 2),
    ("SHELL", 0, 0, 0), ("BASE_CORE_SYS_RES_CHECK", 0, 2, 2),
    ("PLATFORM_HWI_LIMIT", 24, 48, 72), ("HWI_STACK_SIZE", 512, 512, 1024),
    ("EXC_STACK_SIZE", 0, 0, 512), ("NMI_STACK_SIZE", 0, 0, 0), ("IRQ_STACK_SIZE", 512, 512, 1024),
    ("KERNEL_MEM_SLAB_EXTENTION", 0, 0, 2), ("MEM_TASK_STAT", 0, 0, 2),
]
TIER_IDX = {"tiny": 1, "small": 2, "standard": 3}
MEM_MEMBER = {"tiny": "KERNEL_MEM_BESTFIT_LITTLE", "small": "KERNEL_MEM_BESTFIT_LITTLE", "standard": "KERNEL_MEM_TLSF"}
WAIT_MEMBER = {"small": "MUTEX_WAITMODE_FIFO", "standard": "MUTEX_WAITMODE_PRIO"}

CHILD_PARENT = {"BASE_CORE_SWTMR_LIMIT": "BASE_CORE_SWTMR", "BASE_CORE_SWTMR_IN_ISR": "BASE_CORE_SWTMR",
                "BASE_IPC_SEM_LIMIT": "BASE_IPC_SEM", "BASE_IPC_MUX_LIMIT": "BASE_IPC_MUX",
                "BASE_IPC_QUEUE_LIMIT": "BASE_IPC_QUEUE"}
SYM_EXP = {s: (t, v, st) for s, t, v, st in T72}


def test_case():
    d = mkcase("ItPreset003")
    lines = []
    total_pass = total_dev = total_fail = 0
    for board in ("qemu", "ws63"):
        for tier in ("tiny", "small", "standard"):
            f = f"{OUT}/itp002/{board}_{tier}.config"
            k = kload(f)
            npass = ndev = nfail = 0

            def dev(sym, reason):
                nonlocal ndev
                ndev += 1
                lines.append(f"  DEV  {sym}({reason})")

            def is_dev(sym, board, tier, actual):
                if sym in ("KERNEL_MEM_SLAB_EXTENTION", "MEM_TASK_STAT") and tier == "standard":
                    return '8.2 MEM choice=TLSF makes it invisible'
                if sym == "KERNEL_BACKTRACE" and board == "ws63" and tier in ("tiny", "small"):
                    return 'MEM_LEAKCHECK select pass-through deviation'
                if sym == "KERNEL_SIGNAL" and board == "ws63":
                    return 'ARCH_ARM_CORTEX_M architecture gate, invisible on the riscv board'
                return None
            for sym, tv, sv, stv in T72:
                exp = (tv, sv, stv)[TIER_IDX[tier] - 1]
                if exp is None:
                    continue
                parent = CHILD_PARENT.get(sym)
                if parent is not None and SYM_EXP[parent][TIER_IDX[tier] - 1] == 0:
                    continue
                s = k.syms.get(sym)
                raw = s.str_value if s is not None else None
                actual = {"y": 2, "n": 0, "m": 1}.get(raw, raw)
                try:
                    actual = int(actual)
                except (TypeError, ValueError):
                    pass
                if actual == exp:
                    npass += 1
                    continue
                reason = is_dev(sym, board, tier, actual)
                if reason:
                    dev(sym, f"{reason}, expected{exp} actual{actual}")
                else:
                    nfail += 1
                    lines.append(f"  FAIL {sym}: expect={exp} actual={actual}")
            for name, expm in (("MEM choice", MEM_MEMBER[tier]),):
                act = tri(k, expm)
                others = [m for m in ("KERNEL_MEM_TLSF", "KERNEL_MEM_BESTFIT", "KERNEL_MEM_BESTFIT_LITTLE")
                          if tri(k, m) == 2]
                if act == 2:
                    npass += 1
                elif (board == "qemu" and tier == "standard" and tri(k, "KERNEL_MEM_TLSF") == 2):
                    dev("MEM choice", '8.2 evidence: tlsf (expected scope to be confirmed)')
                elif board == "ws63" and tri(k, "KERNEL_MEM_BESTFIT") == 2:
                    dev("MEM choice", 'vendor explicit LOSCFG_KERNEL_MEM_BESTFIT=y kept by D10')
                else:
                    nfail += 1
                    lines.append(f"  FAIL MEM choice: expect={expm} actual={others}")
            if tier in WAIT_MEMBER:
                expm = WAIT_MEMBER[tier]
                if tri(k, expm) == 2:
                    npass += 1
                elif board == "ws63" and tri(k, "MUTEX_WAITMODE_PRIO") == 2:
                    dev("MUTEX_WAITMODE", 'vendor explicit PRIO kept by D10, expected FIFO')
                else:
                    nfail += 1
            lines.append(f"[{board}_{tier}] PASS={npass} DEV={ndev} FAIL={nfail}")
            total_pass += npass; total_dev += ndev; total_fail += nfail
    open(f"{d}/raw_output.txt", "w").write("\n".join(lines) + "\n")
    checks = [('six configurations executed', "FAIL=0", f"FAIL={total_fail}", total_fail == 0),
              ('registered deviations (defect 1, pass-through, 8.2, D10)', ">0", f"{total_dev} items", total_dev > 0)]
    record("ItPreset003", checks)


def it_preset_003():
    test_add_case("ItPreset003", test_case, TEST_LOS, TEST_FN_BUILDTOOL_RAMPRESET, TEST_LEVEL0, TEST_FUNCTION)
