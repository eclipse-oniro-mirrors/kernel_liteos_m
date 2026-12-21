/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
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
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#ifndef _UTS_PHASE_H
#define _UTS_PHASE_H

#include "los_typedef.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

/*
 * UTS (Unified Test Suite) two-phase handshake.
 *
 * The kernel coordinator (IT_TST_INI, TestTaskEntry in osTest.c) and the
 * usr runner (the boxA test entry, usr_demo/tboxA/boxA_test_main.c)
 * synchronize through g_utsPhase in COMMON_RAM (MPU R1: RW from both
 * worlds) - no new syscall ABI, no cross-pool SIDs:
 *
 *   kernel: OsBoxInit -> kernel suites -> g_utsPhase = GO
 *   usr:    park while != GO -> usr suites -> g_utsPhase = DONE
 *   kernel: poll (bounded) for DONE -> unified final report
 *
 * The variable is DEFINED in src/uts_phase.c, compiled once in the
 * usr_demo box_usr_test module so it lands in COMMON_RAM via the lds
 * file-name routing; non-BOX builds never link it.
 */

#define UTS_PHASE_IDLE 0u /* zeroed by startup: boxes not yet released */
#define UTS_PHASE_GO   1u /* kernel phase finished, usr phase may run */
#define UTS_PHASE_DONE 2u /* usr phase finished, final report may print */

/*
 * MULTI-BOX CONCURRENCY
 * ---------------------------------------------------------------------------
 * This build runs TWO usr suites (boxA and boxB) AT THE SAME TIME. That is
 * deliberate: the point is to prove the boxes are isolated, so they must run
 * concurrently and still not disturb each other.
 *
 * What makes concurrency safe is NOT this file - it is the per-world isolation
 * of the iCunit runner (see iCunit.inc: pass/fail totals, case slot, errLine,
 * module stats are all indexed by the calling world). Without that, two suites
 * sharing one case slot and one errLine would corrupt each other's results and
 * could even report a failure as a pass.
 *
 * The handshake here is correspondingly simple:
 *
 *     kernel:  g_utsPhase = GO          (broadcast: every box may start)
 *              wait until g_utsDoneCount == g_utsBoxCount
 *     box:     park while g_utsPhase != GO
 *              run its suite
 *              g_utsDoneCount++          (under the scheduler lock)
 *
 * g_utsBoxCount is published by the kernel (it can read the box config, the
 * boxes cannot) so the wait has an exact expected value instead of a timeout.
 */


/*
 * Coordinator wait loop: UTS_USR_TIMEOUT_POLLS x UTS_USR_POLL_TICKS ticks.
 *
 * NOTE this board's tick measures ~1s (not the configured 1ms - pre-existing
 * SysTick quirk, see the calibrate line), so the budget is much longer in wall
 * clock than the numbers suggest.
 *
 * History, so nobody has to rediscover it:
 *   120 x 5 = 600 ticks was TOO SHORT once a second usr suite was added. boxA
 *   needs ~650 ticks (its Tsk group parks on LOS_TaskDelay between probe
 *   create/exit/recycle rounds), so the coordinator timed out with FOUR boxA
 *   cases and ALL FIVE boxB cases still pending:
 *
 *       [UTS] usr phase HUNG (timeout) at token 1, kernel results only
 *       ... 164 ms later ...
 *       UTS: boxA done, handing over to boxB
 *
 *   The report showed 33 of 37 boxA cases and none of boxB's - not because
 *   anything was miscounted, but because the run was cut short.
 *
 * 600 x 2 = 1200 ticks gave ~2x headroom over the measured boxA cost, and the
 * finer 2-tick poll keeps the HUNG verdict prompt. Two things have since eaten
 * that margin: the mem/task groups grew (create/exit/recycle rounds plus the
 * static-stack and starvation cases), and a LOS_TaskDelay(2) poll can return
 * after one tick instead of two, so the budget shrinks by half. Measured boxA
 * cost is now ~1400-1600 ticks, and the loop consumed 580-655 polls, i.e.
 * anything from 1.2 to 2.4 ticks per poll. 1200 polls therefore sat on the
 * edge (a run that polls at 1 tick each times out while boxA is still going).
 * 3000 x 2 gave at least 3000 ticks, ~2x the then-current suite. The POSIX
 * pthread/mutex suites (139 cases) plus the sec/misc groups have since been
 * added to boxA, which pushed a full run past that budget, so the cap is now
 * 8000 polls (>= 8000 ticks, ~1.5x the measured ~5000-tick run). A genuine
 * hang is still reported rather than silently truncated, just later.
 */
#define UTS_USR_TIMEOUT_POLLS 8000
#define UTS_USR_POLL_TICKS    2

extern volatile UINT32 g_utsPhase;

/* Number of usr suites released; set by the kernel before GO. */
extern volatile UINT32 g_utsBoxCount;

/* Sequential-mode baton: boxA raises it, boxB waits on it.
 * Unused when UTS_CONCURRENT_MODE == 1. */
extern volatile UINT32 g_utsTurnB;

/* Kernel-created IPC resources, published for the delete-permission
 * cases: a box must not be able to delete any of them (0 = not created). */
extern volatile UINT32 g_utsKernelMuxSid;
extern volatile UINT32 g_utsKernelSemSid;
extern volatile UINT32 g_utsKernelQueSid;
extern volatile UINT32 g_utsKernelEvtSid;

/* boxA-created IPC resources for the cross-box delete case (0 = none),
 * and the flag boxB sets when it has finished with them. */
extern volatile UINT32 g_utsBoxAMuxSid;
extern volatile UINT32 g_utsBoxASemSid;
extern volatile UINT32 g_utsBoxAQueSid;
extern volatile UINT32 g_utsBoxAEvtSid;
extern volatile UINT32 g_utsBoxAResDone;
extern volatile UINT32 g_utsBoxAResLost;

#ifdef LOSCFG_TEST_BOX_USR_IPC_SHMEM
/* Shared-memory acceptance cases (definitions and ownership in uts_phase.c). */
/* g_utsShmStep is the handshake: each box advances it after its own step and the other box waits for it. */
#define UTS_SHM_STEP_CREATED    1U   /* boxA: region created and published */
#define UTS_SHM_STEP_DENIED     2U   /* boxB: confirmed LOS_ShmGet is refused before the grant */
#define UTS_SHM_STEP_GRANTED    3U   /* boxA: boxB granted, attach enabled, boxA attached */
#define UTS_SHM_STEP_B_WROTE    4U   /* boxB: attached, read boxA's value, wrote its own */
#define UTS_SHM_STEP_A_READ     5U   /* boxA: read boxB's value, wrote a second one */
#define UTS_SHM_STEP_B_DONE     6U   /* boxB: read the second value and detached */
extern volatile UINT32 g_utsShmStep;
extern volatile UINT32 g_utsShmSid;           /* boxA writes: handle of the region */
extern volatile UINT32 g_utsShmSize;          /* boxA writes: size returned by create */
extern volatile UINT32 g_utsShmBoxBValue;     /* boxB writes: value it read back from the region */
extern volatile UINT32 g_utsShmBoxBAttachRet; /* boxB writes: return value of LOS_ShmAttach */

/* Handshake of the permission cases SHM-A-004 / SHM-B-002 (one box writes each variable). */
#define UTS_SHM2_STEP_CREATED   1U   /* boxA: region created, SId published, boxB not granted */
#define UTS_SHM2_STEP_CHECKED   2U   /* boxB: checked the refused access, done with the region */
#define UTS_SHM2_STEP_GRANTED   3U   /* boxA: boxB granted, access flag set to ATTACH */
#define UTS_SHM2_STEP_USED      4U   /* boxB: attached, read and wrote, detached */
#define UTS_SHM2_STEP_DEGRANTED 5U   /* boxA: grant revoked, access flag set to DETACH */
#define UTS_SHM2_STEP_DENIED    6U   /* boxB: confirmed the access is refused again */
#define UTS_SHM2_STEP_DONE      7U   /* boxA: region deleted, handshake finished */
extern volatile UINT32 g_utsShm2Step;
extern volatile UINT32 g_utsShm2Sid;            /* boxA writes: handle of the region */
extern volatile UINT32 g_utsShm2Size;           /* boxA writes: size returned by create */
extern volatile UINT32 g_utsShm2Value;          /* both write: value exchanged through the region */
extern volatile UINT32 g_utsShm2BoxBFails;      /* boxB writes: failure count of its checks */
#endif

#ifdef LOSCFG_TEST_BOX_USR_EXT
/* Kernel decoy-task id created/removed by osTest.c around the usr phase (0 = not created): the raw delete syscall must refuse it, ItLosBox017 re-checks. */
extern volatile UINT32 g_utsKernelTaskId;
#endif
#ifdef LOSCFG_BOX
VOID UtsKernelIpcCreate(VOID);
VOID UtsKernelIpcDestroy(VOID);
#endif

/*
 * Completion flags, ONE SLOT PER WORLD - deliberately NOT a shared counter.
 *
 * A shared `g_utsDoneCount++` needs a lock, and a box cannot take one:
 * SCHEDULER_LOCK expands to LOS_SpinLockSave -> ArchIntLock (PRIMASK/cpsid),
 * which lives in KERNEL_FLASH. Executing it from user mode is an IACCVIOL -
 * measured: PC = ArchIntLock+0x0, LR = boxBTestEntry+0x65, box destroyed.
 * boxB also has no mux left to use instead (its single slot is the heap lock).
 *
 * So the design removes the sharing instead of guarding it: each box writes
 * only its own slot (single writer, no read-modify-write), and the kernel scans
 * them. On this single-core target a plain aligned store is atomic, so no lock
 * is required at all.
 *
 *     world 0 = kernel (never written here)
 *     world 1 = boxA
 *     world 2 = boxB
 */
/*
 * CONCURRENCY SWITCH - the A/B lever for the box-interference investigation.
 *
 *   1  both boxes are released by the SAME GO broadcast and run their suites
 *      at the same time. This is the configuration that exposes races, and the
 *      one under test.
 *   0  boxB parks until boxA has finished (sequential). Use it as the control:
 *      if the same failure disappears here, the defect is concurrency-specific
 *      rather than a plain logic bug.
 *
 * The flag only changes WHEN the second box is released; everything else (the
 * per-world iCunit state, the done flags, the suites themselves) is identical,
 * so a difference between the two runs is attributable to overlap alone.
 *
 * NOTE g_utsTurnB is the sequential-mode baton: boxA raises it on completion and
 * boxB waits on it. In concurrent mode it is never written.
 */
#ifndef UTS_CONCURRENT_MODE
#ifdef LOSCFG_PLATFORM_HI3322
/* HI3322 control run: boxA's suite runs to completion first, then hands the
 * baton to boxB (see the g_utsTurnB note above). The suites are independent
 * (own heap pool, own IPC objects, per-world iCunit state), so this only
 * removes the overlap: with both boxes printing concurrently each froze and
 * one box's line was cut in half by the other world's traffic. Every other
 * board keeps concurrent mode. */
#define UTS_CONCURRENT_MODE  0
#else
#define UTS_CONCURRENT_MODE  1
#endif
#endif

#ifdef LOSCFG_TEST_BOX_FAULT
#define UTS_PROBE_ARMED 1U
#define UTS_PROBE_RETURNED 2U
extern volatile UINT32 g_utsProbeState;       /* failing box writes, see uts_box_fault.h */
extern volatile UINT32 g_utsProbeDestroyed;   /* kernel releases the surviving box */
extern volatile UINT32 g_utsProbeScratch;     /* failing box writes: a read that should not return */
#endif

#define UTS_DONE_WORLD_NUM  3
extern volatile UINT32 g_utsDoneByWorld[UTS_DONE_WORLD_NUM];

/* Convenience for the coordinator: TRUE when every released suite is done. */
extern UINT32 ICunitUtsAllDone(UINT32 boxCount);

/*
 * "Is boxB taking part?" - decided by the KERNEL and published here.
 *
 * boxA's entry runs in USER mode and therefore CANNOT read g_userBoxCBArr:
 * that array lives in KERNEL_RAM (0x20000320 on this target) and an
 * unprivileged load from there is a MemManage DACCVIOL - measured, right after
 * boxA finished its suites (PC = boxTestEntry+0x44, FaultAddr = &g_userBoxCBArr
 * [1].boxEntryTask = 0x20000480). So the box does not ask "does boxB exist?";
 * the coordinator that CAN see the config answers once, here, in COMMON_RAM
 * (MPU R1, readable by both worlds).
 *
 *   1  boxA hands the baton to boxB after its own run
 *   0  boxA ends the chain directly (boxB has no entry task this build)
 */
extern volatile UINT32 g_utsHasBoxB;

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */

#endif /* _UTS_PHASE_H */
