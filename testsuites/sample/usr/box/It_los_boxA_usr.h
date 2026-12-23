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

#ifndef _IT_LOS_BOXA_USR_H
#define _IT_LOS_BOXA_USR_H

/* UTS usr-world BOX suite cases: the FILE NAME carries "boxA" on purpose -
 * the boxes.ld selectors route every object whose name matches *boxA*.o
 * into the boxA flash/RAM slots (usr-executable). */

#include "osTest.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

/* The kernel-side user-stack check gates on LOSCFG_BASE_CORE_TSK_MIN_STACK_SIZE,
 * which the FPU frames force to 2048 on HI3322 (other boards keep 0x400). */
#ifdef LOSCFG_PLATFORM_HI3322
#define BOX_USR_STATIC_STACK_SIZE   0x800U
#else
#define BOX_USR_STATIC_STACK_SIZE   0x400U
#endif

extern UINT8 g_boxUsrStaticStack[BOX_USR_STATIC_STACK_SIZE];

/* Module-subdir functional cases (task/sem/condvar/queue/event/swtmr):
 * ids follow the file names, same convention as the mem cases. */
VOID ItLosBoxUsrTask001(VOID);
VOID ItLosBoxUsrTask002(VOID);
VOID ItLosBoxUsrTask003(VOID);
VOID ItLosBoxUsrTask004(VOID);
VOID ItLosBoxUsrTask010(VOID);
VOID ItLosBoxUsrTask011(VOID);
VOID ItLosBoxUsrSem001(VOID);
VOID ItLosBoxUsrCondvar001(VOID);
VOID ItLosBoxUsrEvent002(VOID);
VOID ItLosBoxUsrSwtmr002(VOID);
VOID ItLosBoxUsrQueue001(VOID);
VOID ItLosBoxUsrQueue002(VOID);
VOID ItLosBoxUsrQueue003(VOID);
VOID ItLosBoxUsrQueue004(VOID);
VOID ItLosBoxUsrQueue005(VOID);
VOID ItLosBoxUsrEvent003(VOID);
VOID ItLosBoxUsr008(VOID);
VOID ItLosBoxUsr009(VOID);
VOID ItLosBoxUsr010(VOID);
VOID ItLosBoxUsr011(VOID);
VOID ItLosBoxUsr012(VOID);
VOID ItLosBoxUsr013(VOID);
VOID ItLosBoxUsr014(VOID);
VOID ItLosBoxUsr015(VOID);
VOID ItLosBoxUsr016(VOID);
VOID ItLosBoxUsr017(VOID);

/* POSIX pthread cases (pthread/): the POSIX bodies run unprivileged in the
 * box, so the same API is exercised from user mode. */
VOID ItLosBoxUsrPthread001(VOID);
VOID ItLosBoxUsrPthread002(VOID);

/* Security checks (sec/): user-address validation, task-id and IPC delete permission. */
VOID ItLosBoxUsrSecQueue001(VOID);
VOID ItLosBoxUsrSecTask001(VOID);
VOID ItLosBoxUsrSecTask002(VOID);
VOID ItLosBoxUsrSecTask003(VOID);
VOID ItLosBoxUsrSecTask004(VOID);
VOID ItLosBoxUsrSecIpc001(VOID);
VOID ItLosBoxUsrSecTick001(VOID);
VOID ItLosBoxUsrSecPrint001(VOID);

#ifdef LOSCFG_TEST_BOX_USR_IPC_SHMEM
/* Shared-memory cases (shm/): cross-box exchange with boxB, API argument and error paths. */
VOID ItLosBoxUsrShm001(VOID);
VOID ItLosBoxUsrShm002(VOID);
VOID ItLosBoxUsrShm003(VOID);
VOID ItLosBoxUsrShm004(VOID);
#endif

VOID ItLosBoxUsrMem001(VOID);
VOID ItLosBoxUsrMem002(VOID);
VOID ItLosBoxUsrMem003(VOID);
VOID ItLosBoxUsrMem004(VOID);
VOID ItLosBoxUsrMem005(VOID);
VOID ItLosBoxUsrMem006(VOID);
VOID ItLosBoxUsrMem007(VOID);
VOID ItLosBoxUsrMem008(VOID);
VOID ItLosBoxUsrMemApi001(VOID);
VOID ItLosBoxUsrMemApi002(VOID);
VOID ItLosBoxUsrMemApi003(VOID);
VOID ItLosBoxUsrMemApi004(VOID);
VOID ItLosBoxUsrMemApi005(VOID);
VOID ItLosBoxUsrMemApi006(VOID);
VOID ItLosBoxUsrMemApi008(VOID);
VOID ItLosBoxUsrMemApi009(VOID);
VOID ItLosBoxUsrMemApi010(VOID);
VOID ItLosBoxUsrMemApi011(VOID);
VOID ItLosBoxUsrMemC001(VOID);
VOID ItLosBoxUsrMemC006(VOID);
VOID ItLosBoxUsrMemE001(VOID);
VOID ItLosBoxUsrMemF002(VOID);
VOID ItLosBoxUsrMemF003(VOID);
VOID ItLosBoxUsrMemTsk001(VOID);
VOID ItLosBoxUsrMemTsk002(VOID);
VOID ItLosBoxUsrMemTsk003(VOID);
VOID ItLosBoxUsrMemTsk004(VOID);
VOID ItLosBoxUsrMemTsk005(VOID);
VOID ItLosBoxUsrMemTsk006(VOID);
VOID ItLosBoxUsrMemTsk007(VOID);
VOID ItLosBoxUsrMemTsk008(VOID);
VOID ItLosBoxUsrMemTsk009(VOID);
VOID ItLosBoxUsrMemTsk010(VOID);

/* Module-subdir usr cases (tick/swtmr/event), registered after the mem
 * block in ItSuiteLosBoxUsr. */
VOID ItLosBoxUsrTick001(VOID);
VOID ItLosBoxUsrTick002(VOID);
VOID ItLosBoxUsrTick003(VOID);
VOID ItLosBoxUsrTick004(VOID);
VOID ItLosBoxUsrTick005(VOID);
VOID ItLosBoxUsrTick006(VOID);
VOID ItLosBoxUsrTick007(VOID);
VOID ItLosBoxUsrTick008(VOID);
VOID ItLosBoxUsrTick009(VOID);
VOID ItLosBoxUsrSwtmr001(VOID);
VOID ItLosBoxUsrEvent001(VOID);

VOID ItLosBoxUsrMisc001(VOID);
VOID ItLosBoxUsrMisc002(VOID);
VOID ItLosBoxUsrMisc003(VOID);
VOID ItLosBoxUsrMisc004(VOID);
VOID ItLosBoxUsrMisc005(VOID);
VOID ItLosBoxUsrMisc011(VOID);
VOID ItLosBoxUsrMisc007(VOID);
VOID ItLosBoxUsrMisc008(VOID);
VOID ItLosBoxUsrMisc009(VOID);
VOID ItLosBoxUsrMisc010(VOID);
VOID ItLosBoxUsrFs001(VOID);

/* BOX extension cases (ext/, gated by TEST_BOX_USR_EXT and LOSCFG_BASE_IPC_MUX for the mux pair; task_007 registers only while its bug_isolate macro is open). */
#if (LOSCFG_TEST_BOX_USR_EXT == 1)
VOID ItLosBoxUsrTask005(VOID);
VOID ItLosBoxUsrTask006(VOID);
VOID ItLosBoxUsrTask008(VOID);
VOID ItLosBoxUsrSwtmr003(VOID);
VOID ItLosBoxUsrMisc006(VOID);
#ifdef LOSCFG_BASE_IPC_MUX
VOID ItLosBoxUsrMux007(VOID);
VOID ItLosBoxUsrMux008(VOID);
#endif
#if (BOX_BUG_25_TASKDELETE_NO_OWNER_CHECK == 1)
VOID ItLosBoxUsrTask007(VOID);
#endif
/* Table-D POSIX extension cases (sample/posix), registered from boxA only. */
VOID ItSuitePosixPthreadBoxExt(VOID);
VOID ItSuitePosixMutexBoxExt(VOID);
VOID ItSuitePosixSem(VOID);
#endif

/* Mux cases (mux/): same "runs in boxA USER mode" naming contract. Gated by
 * the kernel mux suite's knob so a mux-off product has no dangling symbols. */
#if (LOSCFG_TEST_KERNEL_MUX == 1)
VOID ItLosBoxUsrMux001(VOID);
VOID ItLosBoxUsrMux002(VOID);
VOID ItLosBoxUsrMux003(VOID);
VOID ItLosBoxUsrMux004(VOID);
VOID ItLosBoxUsrMux005(VOID);
VOID ItLosBoxUsrMux006(VOID);
#endif

/* Semaphore cases (sem/): ItLosBoxUsrSem001 is upstream's lifecycle case;
 * 002/003 are the doc-4 box-side gaps, gated like the kernel sem suite. */
#if (LOSCFG_TEST_KERNEL_SEM == 1)
VOID ItLosBoxUsrSem002(VOID);
VOID ItLosBoxUsrSem003(VOID);
VOID ItLosBoxUsrSem004(VOID);
#endif

#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
#ifndef LOSCFG_DYNLOAD_SPLIT_LOAD
VOID ItLosBoxusrDynload001(VOID);
#else
VOID ItLosBoxusrDynload002(VOID);
VOID ItLosBoxusrDynload003(VOID);
#endif
#endif

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */

#endif /* _IT_LOS_BOXA_USR_H */
