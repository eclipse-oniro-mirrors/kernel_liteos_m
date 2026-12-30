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
'ItPreset001: preset infrastructure and presence of the interface list (1001/FT-00).'
import os
import re

from os_test import (KLM, QEMU_VENDOR, TEST_FN_BUILDTOOL_RAMPRESET, TEST_FUNCTION, TEST_LEVEL0,
                     TEST_LOS, kload, record, test_add_case)


def test_case():
    files = [
        ("Kconfig", f"{KLM}/Kconfig"), ("kernel/Kconfig", f"{KLM}/kernel/Kconfig"),
        ("base/mem/Kconfig", f"{KLM}/kernel/base/mem/Kconfig"),
        ("signal/Kconfig", f"{KLM}/kernel/extended/signal/Kconfig"),
        ("fs/vfs/Kconfig", f"{KLM}/fs/vfs/Kconfig"), ("posix/Kconfig", f"{KLM}/lib/posix/Kconfig"),
        ("shell/Kconfig", f"{KLM}/shell/Kconfig"), ("Makefile", f"{KLM}/Makefile"),
        ("tools/apply_preset.py", f"{KLM}/tools/apply_preset.py"),
        ("tools/allnoconfig.py", f"{KLM}/tools/allnoconfig.py"),
        ("los_config.h", f"{KLM}/kernel/include/los_config.h"),
        ("tcb_verify", f"{KLM}/testsuites/sample/kernel/tcb_verify"),
    ]
    checks = [('file present: ' + n, 'present', 'present' if os.path.exists(p) else 'missing', os.path.exists(p)) for n, p in files]
    makefile_src = open(f"{KLM}/Makefile").read()
    checks.append(('Makefile savemenuconfig target', 'present', 'present' if "savemenuconfig:" in makefile_src else 'missing',
                   "savemenuconfig:" in makefile_src))
    checks.append(('Makefile allnoconfig target', 'present',
                   'present' if re.search(r"^allnoconfig:", makefile_src, re.M) else 'missing',
                   bool(re.search(r"^allnoconfig:", makefile_src, re.M))))
    k = kload(QEMU_VENDOR)
    strscan = set()
    for sym in k.unique_defined_syms:
        for dv, cond in sym.defaults:
            if "KERNEL_RAM_PRESET" in str(cond):
                strscan.add(sym.name); break
    checks.append(('managed count scanned by str(cond) (defect 2 scope)', "61", str(len(strscan)), len(strscan) == 61))
    sym34 = ["KERNEL_BACKTRACE", "KERNEL_CPUP", "PLATFORM_EXC", "BASE_CORE_TSK_LIMIT",
             "BASE_CORE_TSK_MIN_STACK_SIZE", "BASE_CORE_TSK_IDLE_STACK_SIZE", "BASE_CORE_TSK_SWTMR_STACK_SIZE",
             "BASE_CORE_SWTMR", "BASE_CORE_SWTMR_LIMIT", "BASE_CORE_SWTMR_IN_ISR", "BASE_IPC_EVENT",
             "BASE_IPC_SEM", "BASE_IPC_SEM_LIMIT", "BASE_IPC_MUX", "BASE_IPC_MUX_LIMIT",
             "BASE_IPC_QUEUE", "BASE_IPC_QUEUE_LIMIT",
             "KERNEL_MEM_SLAB_EXTENTION", "MEM_TASK_STAT", "KERNEL_SIGNAL", "FS_VFS",
             "POSIX_THREAD_API", "POSIX_MALLOC_API",
             "POSIX_SEM_API", "POSIX_CLOCK_API", "POSIX_MQUEUE_API", "POSIX_PIPE_API",
             "SHELL", "BASE_CORE_SYS_RES_CHECK",
             "PLATFORM_HWI_LIMIT", "HWI_STACK_SIZE",
             "EXC_STACK_SIZE", "NMI_STACK_SIZE", "IRQ_STACK_SIZE"]
    ksrc = ""
    for root, _, fs in os.walk(KLM):
        for fn in fs:
            if fn == "Kconfig" and "/testsuites" not in root:
                ksrc += open(os.path.join(root, fn)).read()

    def has_tier_default(name):
        m = re.search(rf"config {name}\b.*?(?=\nconfig |\nchoice |\nmenuconfig |\nendchoice |\Z)", ksrc, re.S)
        return bool(m and re.search(r"default .* if KERNEL_RAM_PRESET", m.group(0)))
    nsym = sum(1 for n in sym34 if has_tier_default(n))
    ch_choice = len(re.findall(r"^\s*default (KERNEL_MEM_BESTFIT_LITTLE|MUTEX_WAITMODE_PRIO) if KERNEL_RAM_PRESET",
                                ksrc, re.M))
    checks.append(('symbol-level managed (default of the tier condition in the source)', "34", str(nsym), nsym == 34))
    checks.append(('choice-level managed (choice default if tier)', "2", str(ch_choice), ch_choice == 2))
    real_in_scan = sum(1 for n in sym34 if n in strscan)
    checks.append(('all real symbol-level items are in the scanned set', "34", str(real_in_scan), real_in_scan == 34))
    checks.append(('false matches (61-34)', "27", str(len(strscan) - real_in_scan), len(strscan) - real_in_scan == 27))
    record("ItPreset001", checks)


def it_preset_001():
    test_add_case("ItPreset001", test_case, TEST_LOS, TEST_FN_BUILDTOOL_RAMPRESET, TEST_LEVEL0, TEST_FUNCTION)
