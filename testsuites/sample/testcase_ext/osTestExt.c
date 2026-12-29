/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */
/*
 * Extension-suite entry points. Each one mirrors a baseline entry function of the
 * same name and calls only the suites that are not part of the LINUX baseline.
 * osTest.c calls them under LOSCFG_TEST_SUITE_EXTENSION.
 */
#include "osTest.h"

extern VOID ItSuiteFatfs(VOID);
extern VOID ItSuiteLosAtomicExt(VOID);
extern VOID ItSuiteLosCache(VOID);
extern VOID ItSuiteLosCppsupport(VOID);
extern VOID ItSuiteLosCpup(VOID);
extern VOID ItSuiteLosCpupObsolete(VOID);
extern VOID ItSuiteLosDynload(VOID);
extern VOID ItSuiteLosEventExt(VOID);
extern VOID ItSuiteLosExc(VOID);
extern VOID ItSuiteLosHpl(VOID);
extern VOID ItSuiteLosHwiExt(VOID);
extern VOID ItSuiteLosLmsExt(VOID);
extern VOID ItSuiteLosMemExt(VOID);
extern VOID ItSuiteLosMisc(VOID);
extern VOID ItSuiteLosMuxExt(VOID);
extern VOID ItSuiteLosPerf(VOID);
extern VOID ItSuiteLosPmExt(VOID);
extern VOID ItSuiteLosQueueExt(VOID);
extern VOID ItSuiteLosRwsem(VOID);
extern VOID ItSuiteLosSemExt(VOID);
extern VOID ItSuiteLosShell(VOID);
extern VOID ItSuiteLosSignalExt(VOID);
extern VOID ItSuiteLosSwtmrExt(VOID);
extern VOID ItSuiteLosTaskExt(VOID);
extern VOID ItSuiteLosTcbVerify(VOID);
extern VOID ItSuiteLosTrace(VOID);
extern VOID ItSuiteLosUart(VOID);
extern VOID ItSuiteSmpCpup(VOID);
extern VOID ItSuiteSmpEvent(VOID);
extern VOID ItSuiteSmpHwi(VOID);
extern VOID ItSuiteSmpMux(VOID);
extern VOID ItSuiteSmpQueue(VOID);
extern VOID ItSuiteSmpSem(VOID);
extern VOID ItSuiteSmpSwtmr(VOID);
extern VOID ItSuiteSmpTask(VOID);
extern VOID ItSuitePosixIo(VOID);
extern VOID ItSuitePosixMqueueExt(VOID);
extern VOID ItSuitePosixMutexExt(VOID);
extern VOID ItSuitePosixPthreadExt(VOID);
extern VOID ItSuitePosixRwlock(VOID);
extern VOID ItSuitePosixSignal(VOID);
extern VOID ItSuitePosixTime(VOID);
extern VOID PthreadFuncTestSuiteExt(VOID);

void TestKernelExt(void)
{
#if (LOS_KERNEL_ATOMIC_TEST == 1)
    ItSuiteLosAtomicExt();
#if defined(LOSCFG_TEST_UART_DRV)
    ItSuiteLosUart();
#endif
#endif
#if (LOS_KERNEL_CORE_TASK_TEST == 1)
    ItSuiteLosTaskExt();
#endif
#ifdef LOSCFG_KERNEL_SMP
    ItSuiteSmpTask();
#endif
#if (LOS_KERNEL_IPC_QUEUE_TEST == 1)
    ItSuiteLosQueueExt();
#endif
#ifdef LOSCFG_KERNEL_SMP
    ItSuiteSmpQueue();
#endif
#if (LOS_KERNEL_IPC_MUX_TEST == 1)
    ItSuiteLosMuxExt();
#endif
#ifdef LOSCFG_KERNEL_SMP
    ItSuiteSmpMux();
#endif
#if (LOS_KERNEL_IPC_EVENT_TEST == 1)
    ItSuiteLosEventExt();
#endif
#ifdef LOSCFG_KERNEL_SMP
    ItSuiteSmpEvent();
#endif
#if (LOS_KERNEL_IPC_SEM_TEST == 1)
    ItSuiteLosSemExt();
#endif
#ifdef LOSCFG_KERNEL_SMP
    ItSuiteSmpSem();
#endif
#if (LOS_KERNEL_IPC_RWSEM_TEST == 1)
    ItSuiteLosRwsem();
#endif
#if (LOS_KERNEL_CORE_SWTMR_TEST == 1)
    ItSuiteLosSwtmrExt();
#endif
#ifdef LOSCFG_KERNEL_SMP
    ItSuiteSmpSwtmr();
#endif
#if (LOS_KERNEL_HWI_TEST == 1)
    ItSuiteLosHwiExt();
#endif
#ifdef LOSCFG_KERNEL_SMP
    ItSuiteSmpHwi();
#endif
#if (LOS_KERNEL_MEM_TEST == 1)
    ItSuiteLosMemExt();
#if defined(LOSCFG_KERNEL_CPUP) && !defined(LOSCFG_OBSOLETE_API)
    /* The swtmr suites restart cpup statistics (OsCpupStart() resets them) and the guard
     * samples once per LOSCFG_CPUP_SAMPLE_PERIOD: leave it one full period of data
     * before the cpup suites read the statistics. */
    LOS_TaskDelay(2 * LOSCFG_CPUP_SAMPLE_PERIOD);
#endif
#endif
#if (LOS_KERNEL_CORE_CPUP_TEST == 1)
    ItSuiteLosCpup();
#ifdef LOSCFG_KERNEL_SMP
    ItSuiteSmpCpup();
#endif
#endif
#if (LOS_KERNEL_CORE_CPUP_OBSOLETE_TEST == 1)
    ItSuiteLosCpupObsolete();
#endif
#if (LOS_KERNEL_DYNLOAD_TEST == 1)
    ItSuiteLosDynload();
#endif
#if (LOS_KERNEL_HPL_TEST == 1)
    ItSuiteLosHpl();
#endif
#if (LOS_KERNEL_CPPSUPPORT_TEST == 1)
    ItSuiteLosCppsupport();
#endif
#if (LOS_KERNEL_LMS_TEST == 1)
    ItSuiteLosLmsExt();
#endif
#if (LOS_KERNEL_PM_TEST == 1)
    ItSuiteLosPmExt();
#endif
#if (LOS_KERNEL_SIGNAL_TEST == 1)
    ItSuiteLosSignalExt();
#endif
#if (LOS_KERNEL_MISC_TEST == 1)
    ItSuiteLosMisc();
#endif
#if (LOS_KERNEL_CACHE_TEST == 1)
    ItSuiteLosCache();
#endif
#if (LOS_KERNEL_TRACE_TEST == 1)
    ItSuiteLosTrace();
#endif
#if (LOS_KERNEL_PERF_TEST == 1)
    ItSuiteLosPerf();
#endif
#if (LOS_KERNEL_EXC_TEST == 1)
    ItSuiteLosExc();
#endif
#if (LOS_KERNEL_SHELL_TEST == 1)
    ItSuiteLosShell();
#endif
#if (LOS_KERNEL_FATFS_TEST == 1)
    ItSuiteFatfs();
#endif
#if (LOS_KERNEL_TCB_VERIFY_TEST == 1)
    ItSuiteLosTcbVerify();
#endif
}


void ItSuitePosixSampleExt(void)
{
    PthreadFuncTestSuiteExt();
    ItSuitePosixPthreadExt();
    ItSuitePosixMutexExt();
    ItSuitePosixRwlock();
    ItSuitePosixMqueueExt();
    ItSuitePosixTime();
#if defined(LOSCFG_POSIX_PIPE_API)
    ItSuitePosixIo();
#endif
#if defined(LOSCFG_ARCH_ARM_CORTEX_M) && defined(LOSCFG_POSIX_SIGNAL_API)
    ItSuitePosixSignal();
#endif
}
