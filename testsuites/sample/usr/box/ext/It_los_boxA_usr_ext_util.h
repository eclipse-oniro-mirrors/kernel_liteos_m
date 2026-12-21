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

/* ============================================================================
 * It_los_boxA_usr_ext_util.h - shared plumbing for the usr/box/ext cases.
 *
 * Same layout as the mux/ family: helpers are declared here and DEFINED ONCE
 * in It_los_boxusr_ext_util.c. Every case runs in boxA USER mode through the
 * shared iCunit runner. The kernel API binds the PLAIN names (COMMON_TEXT usr
 * wrappers and syscall veneers); the #ifdef self-check catches a TU compiled
 * under the kernel rename root.
 *
 * Task budget: boxA owns a small task pool (the entry task and the box swtmr
 * task are permanent tenants), so a case keeps at most ONE child alive and
 * hands its user stack back before it returns - iCunit's ResLeak check
 * compares the task count before and after every case.
 * ========================================================================== */
#ifndef _IT_LOS_BOXA_EXT_UTIL_H
#define _IT_LOS_BOXA_EXT_UTIL_H
#include "osTest.h"
#include "syscalls.h"
/* Kconfig TEST_BOX_USR_EXT gates the whole ext/ family (see BUILD.gn). */
#if (LOSCFG_TEST_BOX_USR_EXT == 1)
#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif
/* The smallest stack a box task may have is LOSCFG_BASE_CORE_TSK_MIN_STACK_SIZE;
 * 0x400 keeps the alignment LOSCFG_STACK_POINT_ALIGN_SIZE happy as well. The
 * case bodies run at the entry task's priority, so a child at 5 only runs
 * while a case yields or delays. */
#define BOX_EXT_TASK_STACK_SIZE  0x400U
/* Task stacks must be aligned to LOSCFG_STACK_POINT_ALIGN_SIZE (two pointers
 * on Cortex-M); a plain LOS_MemAlloc only guarantees the pool alignment. */
#define BOX_EXT_STACK_ALIGN      ((UINT32)(sizeof(UINTPTR) * 2U))
#define BOX_EXT_CHILD_PRIO       5U
/* Poll budget (the board ticks at LOSCFG_BASE_CORE_TICK_PER_SECOND). */
#define BOX_EXT_WAIT_SPIN        50U
#define BOX_EXT_WAIT_TICKS       2U
/* Let a returned child run its exit trampoline, then hand its user stack back
 * to the box heap (the two-stage recycle, see MEM-TSK-002). */
#define BOX_EXT_REAP_TICKS       5U
/* A "never wakes during the case" delay for children the case deletes. */
#define BOX_EXT_LONG_DELAY       100000U
/* LOS_TaskStackRecycle is a usr-world wrapper, not a syscall entry, so it has
 * no prototype in syscalls.h. */
extern VOID LOS_TaskStackRecycle(VOID);
/* The box heap the usr LOS_TaskCreate wrapper allocates user stacks from. */
extern UINTPTR g_boxLocalPool[];
/* Create one detached box task whose user stack comes from the box heap (the
 * usr LOS_TaskCreate wrapper). Returns the kernel error code verbatim. */
extern UINT32 BoxExtSpawn(TSK_ENTRY_FUNC entry, const CHAR *name, UINT32 *taskId);
/* Poll `state` until it equals `expect`, yielding between rounds. Returns TRUE
 * when the value was reached. */
extern BOOL BoxExtWaitState(const volatile UINT32 *state, UINT32 expect);
/* One bounded wait for the exit trampoline, then drain the kernel-side and the
 * queued user stacks of the tasks that died meanwhile. */
extern VOID BoxExtReap(VOID);
#endif /* LOSCFG_TEST_BOX_USR_EXT == 1 */
#endif /* _IT_LOS_BOXA_EXT_UTIL_H */
