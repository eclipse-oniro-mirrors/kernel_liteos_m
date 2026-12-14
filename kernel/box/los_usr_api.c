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

#include "los_typedef.h"
#include "los_task.h"
#include "los_tick.h"
#include "los_memory.h"
#include "los_box_pri.h"
#include "los_mux_pri.h"
#include "los_tick.h"
#include "los_memory.h"
#include "los_box_pri.h"
#include "syscalls.h"
#include <stdarg.h>

/* [0] is the current box's pool */
extern UINTPTR g_boxLocalPool[];


LITE_OS_SEC_TEXT_USRSPACE __attribute__((noinline, used))
UINT32 LOS_MS2Tick(UINT32 millisec)
{
    UINT64 delayTick;

    if (millisec == UINT32_MAX) {
        return UINT32_MAX;
    }

    delayTick = (((UINT64)millisec * LOSCFG_BASE_CORE_TICK_PER_SECOND) +
                 OS_SYS_MS_PER_SECOND - 1U) / OS_SYS_MS_PER_SECOND;
    if (delayTick > UINT32_MAX) {
        return UINT32_MAX;
    }
    return (UINT32)delayTick;
}

LITE_OS_SEC_TEXT_USRSPACE __attribute__((noinline, used))
UINT32 LOS_Tick2MS(UINT32 tick)
{
    UINT64 delayMs = ((UINT64)tick * OS_SYS_MS_PER_SECOND) / LOSCFG_BASE_CORE_TICK_PER_SECOND;
    if (delayMs > UINT32_MAX) {
        return UINT32_MAX;
    }
    return (UINT32)delayMs;
}

LITE_OS_SEC_TEXT_USRSPACE __attribute__((noinline, used))
UINT64 LOS_TickCountGet(VOID)
{
    return OsUsrTickCountGet();
}

LITE_OS_SEC_TEXT_USRSPACE __attribute__((noinline, used))
UINT32 LOS_MuxCreate(UINT32 *sId)
{
    return OsMuxCreate(sId, (UINT32)OS_MUX_PROT_PRIO_INHERIT | OS_MUX_TYPE_RECURSIVE);
}

LITE_OS_SEC_TEXT_USRSPACE __attribute__((noinline, used))
UINT32 LOS_TaskCreateOnly(UINT32 *taskId, TSK_INIT_PARAM_S *initParam)
{
    VOID *stack;
    UINTPTR pool;
    UINT32 stackSize;
    UINT32 ret;

    if ((taskId == NULL) || (initParam == NULL)) {
        return LOS_ERRNO_TSK_PTR_NULL;
    }

    if (OS_IN_KER_STATE) {
        return OsTaskCreateOnly(taskId, initParam, NULL, FALSE, NULL);
    } else {
        pool = g_boxLocalPool[0];
    }
    
    stackSize = ALIGN(initParam->uwStackSize, LOSCFG_STACK_POINT_ALIGN_SIZE);
    stack = LOS_MemAllocAlign((VOID *)pool, stackSize,
                              LOSCFG_STACK_POINT_ALIGN_SIZE);
    if (stack == NULL) {
        return LOS_ERRNO_TSK_NO_MEMORY;
    }
    ret = OsTaskCreateOnlyDynamic(taskId, initParam, stack);
    if (ret != LOS_OK) {
        (VOID)LOS_MemFree((VOID *)pool, stack);
        return ret;
    }
    return LOS_OK;
}

LITE_OS_SEC_TEXT_USRSPACE __attribute__((noinline, used))
UINT32 LOS_TaskCreate(UINT32 *taskId, TSK_INIT_PARAM_S *initParam)
{
    UINT32 ret = LOS_TaskCreateOnly(taskId, initParam);

    if (ret != LOS_OK) {
        return ret;
    }
    return LOS_TaskResume(*taskId);
}

LITE_OS_SEC_TEXT_USRSPACE __attribute__((noinline, used))
VOID LOS_TaskStackRecycle(VOID)
{
    VOID *stack;
    UINTPTR pool = g_boxLocalPool[0];

    while ((stack = OsTaskGetRecycleStack()) != NULL) {
        (VOID)LOS_MemFree((VOID *)pool, stack);
    }
}

