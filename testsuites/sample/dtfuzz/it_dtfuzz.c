/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to
 *    endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* dtfuzz suite aggregator: called once from the dtfuzz-only branch of
 * osTest.c TestTaskEntry (LOSCFG_KERNEL_DTFUZZ). 每目标一个 iCunit 用例，
 * 用例内跑覆盖引导引擎循环（见 src/dtfuzz/dtfuzz_engine.c）。
 * 64 目标 = 61 个与旧模拟 fuzz 套件（sample/fuzz）基线 1:1 对应的移植
 * + 3 个 race 族新增（见 los/race_dtfuzz.c）；
 * 11 个隔离崩溃探针不在本批，仍留旧套件 bug_isolate 闭环。 */
#include "osTest.h"
#include "dtfuzz.h"
#include "fuzz_common.h"

extern VOID ItSuiteDtfuzzLosTask(VOID);
extern VOID ItSuiteDtfuzzLosSem(VOID);
extern VOID ItSuiteDtfuzzLosQueue(VOID);
extern VOID ItSuiteDtfuzzLosMux(VOID);
extern VOID ItSuiteDtfuzzLosEvent(VOID);
extern VOID ItSuiteDtfuzzLosSwtmr(VOID);
extern VOID ItSuiteDtfuzzLosMem(VOID);
extern VOID ItSuiteDtfuzzLosMisc(VOID);
extern VOID ItSuiteDtfuzzLosRace(VOID);
extern VOID ItSuiteDtfuzzCmsisThread(VOID);
extern VOID ItSuiteDtfuzzCmsisSem(VOID);
extern VOID ItSuiteDtfuzzCmsisMutex(VOID);
extern VOID ItSuiteDtfuzzCmsisMq(VOID);
extern VOID ItSuiteDtfuzzCmsisEvflag(VOID);
extern VOID ItSuiteDtfuzzCmsisTimer(VOID);
extern VOID ItSuiteDtfuzzCmsisKernel(VOID);
/* posix 组：LOSCFG_POSIX_API 板（WS63/hi3322）才编译（qemu newlib 无 pthread 面） */
#ifdef LOSCFG_POSIX_API
extern VOID ItSuiteDtfuzzPosixPthread(VOID);
extern VOID ItSuiteDtfuzzPosixSem(VOID);
extern VOID ItSuiteDtfuzzPosixMqueue(VOID);
extern VOID ItSuiteDtfuzzPosixMutex(VOID);
extern VOID ItSuiteDtfuzzPosixCond(VOID);
extern VOID ItSuiteDtfuzzPosixRwlock(VOID);
extern VOID ItSuiteDtfuzzPosixAttr(VOID);
extern VOID ItSuiteDtfuzzPosixTime(VOID);
#endif

VOID ItSuiteDtfuzzAll(VOID)
{
    /* 系统资源快照一次：句柄类变异经 FuzzGuard 重定向，绝不触碰
     * fuzz 之前系统已创建的资源（lwip/tick 等，问题40 教训）。
     * 各目标自建资源同 exec 回收，快照全程有效。 */
    FuzzGuardSnapshot();

    ItSuiteDtfuzzLosTask();
    ItSuiteDtfuzzLosSem();
    ItSuiteDtfuzzLosQueue();
    ItSuiteDtfuzzLosMux();
    ItSuiteDtfuzzLosEvent();
    ItSuiteDtfuzzLosSwtmr();
    ItSuiteDtfuzzLosMem();
    ItSuiteDtfuzzLosMisc();
    ItSuiteDtfuzzLosRace();
    ItSuiteDtfuzzCmsisThread();
    ItSuiteDtfuzzCmsisSem();
    ItSuiteDtfuzzCmsisMutex();
    ItSuiteDtfuzzCmsisMq();
    ItSuiteDtfuzzCmsisEvflag();
    ItSuiteDtfuzzCmsisTimer();
    ItSuiteDtfuzzCmsisKernel();
#ifdef LOSCFG_POSIX_API
    ItSuiteDtfuzzPosixPthread();
    ItSuiteDtfuzzPosixSem();
    ItSuiteDtfuzzPosixMqueue();
    ItSuiteDtfuzzPosixMutex();
    ItSuiteDtfuzzPosixCond();
    ItSuiteDtfuzzPosixRwlock();
    ItSuiteDtfuzzPosixAttr();
    ItSuiteDtfuzzPosixTime();
#endif
    DtfuzzStatsPrint();
}
