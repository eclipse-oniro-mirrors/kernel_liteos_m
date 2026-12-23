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

/* UTS usr-world BOX suite: runs in boxA USER mode through the shared
 * iCunit copy (COMMON sections), invoked by the box test entry
 * (usr_demo/tboxA/boxA_test_main.c). Suite hook is declared in osTest.h
 * (ItSuiteLosBoxUsr). */

#include "osTest.h"
#include "It_los_boxA_usr.h"


LOS_TASK_STACK_ALIGN UINT8 g_boxUsrStaticStack[BOX_USR_STATIC_STACK_SIZE]
    __attribute__((section(".boxA.bss"), used));

#if defined(LOSCFG_TEST_BOX_USR)
VOID ItSuiteLosBoxUsr(VOID)
{

#ifdef LOSCFG_TEST_BOX_USR_IPC_SHMEM
    /* First, while the heap is at its cleanest: boxB's shared-memory cases wait for these. */
    ItLosBoxUsrShm001();
    ItLosBoxUsrShm002();
    ItLosBoxUsrShm003();
    ItLosBoxUsrShm004();
#endif

    /* Memory cases (mem/). Baseline first for the cleanest numbers (it does
     * not require a pristine pool - only the accounting identity is
     * asserted); the API groups follow the behaviour groups. */
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
#ifndef LOSCFG_DYNLOAD_SPLIT_LOAD
    ItLosBoxusrDynload001();
#else
    ItLosBoxusrDynload002();
    ItLosBoxusrDynload003();
#endif
#endif
    /* MEM group (mem/): the box heap's own accounting suite. Order inside
     * the group preserved; runs after the dynload pair above. */
    ItLosBoxUsrMem001();
    ItLosBoxUsrMem002();
    ItLosBoxUsrMem003();
    ItLosBoxUsrMem004();
    ItLosBoxUsrMem005();
    ItLosBoxUsrMem006();
    ItLosBoxUsrMem007();
    ItLosBoxUsrMem008();
    ItLosBoxUsrMemApi001();
    ItLosBoxUsrMemApi002();
    ItLosBoxUsrMemApi003();
    ItLosBoxUsrMemApi004();
    ItLosBoxUsrMemApi005();
    ItLosBoxUsrMemApi008();
    ItLosBoxUsrMemApi009();
    ItLosBoxUsrMemApi010();
    ItLosBoxUsrMemApi011();
    ItLosBoxUsrMemC001();
    ItLosBoxUsrMemC006();
    ItLosBoxUsrMemE001();
    ItLosBoxUsrMemF002();
    ItLosBoxUsrMemF003();
    ItLosBoxUsrMemTsk001();
    ItLosBoxUsrMemTsk002();
    ItLosBoxUsrMemTsk003();
    ItLosBoxUsrMemTsk004();
    ItLosBoxUsrMemTsk005();
    ItLosBoxUsrMemTsk006();
    ItLosBoxUsrMemTsk007();
    ItLosBoxUsrMemTsk008();
    ItLosBoxUsrMemTsk009();
    ItLosBoxUsrMemTsk010();


    /* Functional BOX usr cases, module-tagged (task/sem/condvar/queue/
     * event/swtmr subdirs): condvar / event / swtmr / queue / task /
     * semaphore lifecycle. Independent of the heap state. */
    ItLosBoxUsrTask001();
    ItLosBoxUsrTask002();
    ItLosBoxUsrTask003();
    ItLosBoxUsrTask004();
    ItLosBoxUsrTask010();
    ItLosBoxUsrTask011();
    ItLosBoxUsrSem001();
#ifdef LOSCFG_BASE_IPC_CONDVAR
    ItLosBoxUsrCondvar001();
#endif
    ItLosBoxUsrEvent002();
    ItLosBoxUsrSwtmr002();
    ItLosBoxUsrQueue001();
    ItLosBoxUsrQueue002();
    ItLosBoxUsrQueue003();
    ItLosBoxUsrQueue004();
    ItLosBoxUsrQueue005();
    ItLosBoxUsrEvent003();
    ItLosBoxUsr008();
    ItLosBoxUsr009();
    ItLosBoxUsr010();
    ItLosBoxUsr011();
    ItLosBoxUsr012();
    ItLosBoxUsr013();
    ItLosBoxUsr014();
    ItLosBoxUsr015();
    ItLosBoxUsr016();
    ItLosBoxUsr017();
    /* Security checks (sec/): user-address validation, task-id and IPC
     * delete permission. One case per API; each creates and removes its
     * own resources and leaves the box state as it found it. */
    ItLosBoxUsrSecQueue001();
    ItLosBoxUsrSecTask001();
    ItLosBoxUsrSecTask002();
    ItLosBoxUsrSecTask003();
    ItLosBoxUsrSecTask004();
    ItLosBoxUsrSecIpc001();
    ItLosBoxUsrSecTick001();
    ItLosBoxUsrSecPrint001();

#if (LOSCFG_TEST_KERNEL_MUX == 1)
    /* Mux cases (mux/): lifecycle, cross-task contention/timeout, ownership
     * and box-pool quota through the SID veneers. Gated by the kernel mux
     * suite's knob so a mux-off product links none of them. */
    ItLosBoxUsrMux001();
    ItLosBoxUsrMux002();
    ItLosBoxUsrMux003();
    ItLosBoxUsrMux004();
    ItLosBoxUsrMux005();
    ItLosBoxUsrMux006();
#endif
#if (LOSCFG_TEST_KERNEL_SEM == 1)
    /* Semaphore cases (sem/): box-side sem gaps. Same gating contract as the
     * kernel sem suite. */
    ItLosBoxUsrSem002();
    ItLosBoxUsrSem003();
    ItLosBoxUsrSem004();
#endif

    /* MEM-API-006 runs ABSOLUTELY LAST: LOS_MemDeInit leaks the pool LOCK, and
     * under BOX that lock is a MUX drawn from the box mux pool (LIMIT 4, one of
     * them already owned by the heap lock). Keeping it after every other case -
     * including the functional usr ones - stops the leaked slot from starving
     * C001 / C006 / Usr003, which also need muxes. Kernel defect, reported
     * separately. */
#if (LOSCFG_TEST_BOX_USR_EXT == 1)
    /* BOX extension cases (ext/): direct-call covers of syscall slots no
     * other case calls. Kept ahead of MEM-API-006 so they see an untouched
     * box pool - Mux007 fills the whole mux pool for a moment. */
    ItLosBoxUsrTask005();
    ItLosBoxUsrTask006();
#if (BOX_BUG_25_TASKDELETE_NO_OWNER_CHECK == 1)
    /* Evidence run only (bug_isolate.h): the syscall deletes the kernel
     * decoy task; the kernel-side ItLosBox017 then fails with it. */
    ItLosBoxUsrTask007();
#endif
    ItLosBoxUsrTask008();
#ifdef LOSCFG_BASE_IPC_MUX
    ItLosBoxUsrMux007();
    ItLosBoxUsrMux008();
#endif
    ItLosBoxUsrSwtmr003();
    ItLosBoxUsrMisc006();
    /* Coverage-gap cases (2026-12-17 coverage run): entry/priority refusal
     * (task_009), event read negatives (event_004), busy-queue delete
     * (queue_006). */
    ItLosBoxUsrTask009();
    ItLosBoxUsrEvent004();
    ItLosBoxUsrQueue006();
#endif
    ItLosBoxUsrMemApi006();

    /* Module-subdir usr cases: tick readouts, swtmr query/bring-up,
     * SID event clear - all through the syscall face. */
    ItLosBoxUsrTick001();
    ItLosBoxUsrTick002();
    ItLosBoxUsrTick003();
    ItLosBoxUsrTick004();
    ItLosBoxUsrTick005();
    ItLosBoxUsrTick006();
    ItLosBoxUsrTick007();
    ItLosBoxUsrTick008();
    ItLosBoxUsrTick009();
    ItLosBoxUsrSwtmr001();
    ItLosBoxUsrEvent001();
    ItLosBoxUsrMisc001();
    ItLosBoxUsrMisc002();
    /* Migrated from the boxA demo smoke family (cases live in
     * testsuites, not in the target demo): soft-double reachability,
     * FPU register survival, the 8-arg syscall probe. The family's
     * other members already had twins above (mux/sem/queue/event/
     * swtmr/condvar/task/tick cases are their evolved forms). */
    ItLosBoxUsrMisc003();
    ItLosBoxUsrMisc004();
    ItLosBoxUsrMisc005();
    ItLosBoxUsrMisc011();
    ItLosBoxUsrMisc007();
    ItLosBoxUsrMisc008();
    ItLosBoxUsrMisc009();
    ItLosBoxUsrMisc010();
#if !defined(__RISC_V__) /* ARM 线有 FS veneer 族(syscalls_def.h:208~214): fs 用例照常执行 */
    ItLosBoxUsrFs001();
#else
    /* RISCV BOX 端口无 fs syscall veneer, ItLosBoxUsrFs001 暂不注册(见 bug_isolate.h) */
#if defined(KERNEL_BUG_25_BOX_RISCV_FS_VENEER) && KERNEL_BUG_25_BOX_RISCV_FS_VENEER == 1
    ItLosBoxUsrFs001();
#endif
#endif

#ifdef LOSCFG_TEST_POSIX_PTHREAD
    ItSuitePosixPthread();
#endif
#ifdef LOSCFG_TEST_POSIX_MUTEX
    ItSuitePosixMutex();
#endif
#if (LOSCFG_TEST_BOX_USR_EXT == 1)
#ifdef LOSCFG_TEST_POSIX_PTHREAD
    /* Table-D extension cases of the box test-design batch (sample/posix).
     * Registered here only, so they run in USER mode like the two suites
     * above and enter the box-side implementation. */
    ItSuitePosixPthreadBoxExt();
    ItSuitePosixSem();
#endif
#ifdef LOSCFG_TEST_POSIX_MUTEX
    ItSuitePosixMutexBoxExt();
#endif
#endif

}
#else
/* TEST_BOX_USR 关闭时（内核相测试配置）入口保留为空壳：boxA 的测试入口在
 * boxes.ld 里被 KEEP 且无条件调用这里，用例函数不再被引用后由 --gc-sections
 * 从镜像中摘掉，把 COMMON_TEXT 让给内核相套件。 */
VOID ItSuiteLosBoxUsr(VOID)
{
}
#endif
