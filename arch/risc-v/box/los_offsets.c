/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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

#include "los_typedef.h"
#include "los_task_base.h"
#include "arch/cpu.h"
#include "los_arch_context.h"
#include "los_arch_interrupt.h"
#include "los_box_pri.h"
#ifndef GEN_OFFSETS
#include "los_offsets.h"
#endif

/* Marker for tools/gen_offsets.py, wrapped in a C comment because the clang
 * integrated assembler validates inline asm even with -S and rejects a bare
 * "@@..." statement line. */
#define BOX_OFFSET(sym, val) \
    asm volatile("/* @@BOX_OFFSET@@ " #sym " %c0 */" : : "i" ((val)))

_Static_assert(__builtin_offsetof(LosTaskCB, stackPointer) == 0,
               "dispatch asm assumes stackPointer at offset 0");

VOID OsBoxOffsetsEmit(VOID)
{
#ifdef LOSCFG_BOX
#ifndef GEN_OFFSETS
    _Static_assert(TASK_CB_KERNEL_SP == __builtin_offsetof(LosTaskCB, stackPointer), "stale");
    _Static_assert(TASK_CB_TOP_OF_STACK == __builtin_offsetof(LosTaskCB, topOfStack), "stale");
    _Static_assert(TASK_CB_STATUS == __builtin_offsetof(LosTaskCB, taskStatus), "stale");
    _Static_assert(TASK_CB_BOX_CB == __builtin_offsetof(LosTaskCB, boxCB), "stale");
    _Static_assert(TASK_CB_USER_SP == __builtin_offsetof(LosTaskCB, userStackPointer), "stale");
    _Static_assert(TASK_CB_SYSCALL_NEST_CNT == __builtin_offsetof(LosTaskCB, syscallNestCnt), "stale");
    _Static_assert(TASK_CB_CUR_BOX_ID == __builtin_offsetof(LosTaskCB, curBoxId), "stale");
    _Static_assert(BOX_CB_LAYOUT0_TEXT_START == __builtin_offsetof(LosBoxCB, layout[0].boxTextStartAddr),
                   "stale");
    _Static_assert(BOX_CB_LAYOUT0_TEXT_END == __builtin_offsetof(LosBoxCB, layout[0].boxTextEndAddr), "stale");
    _Static_assert(BOX_CB_LAYOUT0_DATA_START == __builtin_offsetof(LosBoxCB, layout[0].boxDataStartAddr),
                   "stale");
    _Static_assert(BOX_CB_LAYOUT0_DATA_END == __builtin_offsetof(LosBoxCB, layout[0].boxDataEndAddr), "stale");
    _Static_assert(BOX_CB_LAYOUT0_MEMPOOL == __builtin_offsetof(LosBoxCB, layout[0].boxMemPoolAddr), "stale");
    /* TaskContext and the trap frame (stack_ops.h CPU_SPECIAL slots 0/1) both
     * keep mstatus/mepc in the first two words. */
    _Static_assert(TASK_CTX_MSTATUS == __builtin_offsetof(TaskContext, mstatus), "stale");
    _Static_assert(TASK_CTX_MEPC == __builtin_offsetof(TaskContext, mepc), "stale");
    _Static_assert(TASK_CTX_MSTATUS == 0, "trap frame slot 0 must be mstatus");
    _Static_assert(TASK_CTX_MEPC == REGBYTES, "trap frame slot 1 must be mepc");
    _Static_assert(TASK_CTX_SIZE == sizeof(TaskContext), "stale");
    _Static_assert(OS_TASK_STATUS_INUSER == 0x0200, "stale");
#endif

    BOX_OFFSET(TASK_CB_KERNEL_SP,        __builtin_offsetof(LosTaskCB, stackPointer));
    BOX_OFFSET(TASK_CB_TOP_OF_STACK,     __builtin_offsetof(LosTaskCB, topOfStack));
    BOX_OFFSET(TASK_CB_STATUS,           __builtin_offsetof(LosTaskCB, taskStatus));
    BOX_OFFSET(TASK_CB_BOX_CB,           __builtin_offsetof(LosTaskCB, boxCB));
    BOX_OFFSET(TASK_CB_USER_SP,          __builtin_offsetof(LosTaskCB, userStackPointer));
    BOX_OFFSET(TASK_CB_SYSCALL_NEST_CNT, __builtin_offsetof(LosTaskCB, syscallNestCnt));
    BOX_OFFSET(TASK_CB_CUR_BOX_ID,       __builtin_offsetof(LosTaskCB, curBoxId));

    BOX_OFFSET(BOX_CB_LAYOUT0_TEXT_START, __builtin_offsetof(LosBoxCB, layout[0].boxTextStartAddr));
    BOX_OFFSET(BOX_CB_LAYOUT0_TEXT_END,   __builtin_offsetof(LosBoxCB, layout[0].boxTextEndAddr));
    BOX_OFFSET(BOX_CB_LAYOUT0_DATA_START, __builtin_offsetof(LosBoxCB, layout[0].boxDataStartAddr));
    BOX_OFFSET(BOX_CB_LAYOUT0_DATA_END,   __builtin_offsetof(LosBoxCB, layout[0].boxDataEndAddr));
    BOX_OFFSET(BOX_CB_LAYOUT0_MEMPOOL,    __builtin_offsetof(LosBoxCB, layout[0].boxMemPoolAddr));

    BOX_OFFSET(TASK_CTX_MSTATUS,          __builtin_offsetof(TaskContext, mstatus));
    BOX_OFFSET(TASK_CTX_MEPC,             __builtin_offsetof(TaskContext, mepc));
    BOX_OFFSET(TASK_CTX_SIZE,             sizeof(TaskContext));
#else
    BOX_OFFSET(BOX_DISABLED,             0);
#endif
}
