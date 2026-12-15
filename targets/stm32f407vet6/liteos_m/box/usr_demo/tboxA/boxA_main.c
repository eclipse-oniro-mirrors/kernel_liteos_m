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

/* boxA_main.c - boxA demo entry + resource tables.
 *
 * The demo is init + heartbeat only: the former smoke family now
 * lives in the UTS usr suite by category
 * (testsuites/sample/usr/box/). The resource tables below are
 * referenced by boxes_auto.cfg. */

#include "stdio.h"
#include <math.h>            /* frexp - routed into COMMON_TEXT, see liteos.ld */
#if defined(LOSCFG_BOX) && (LOSCFG_BASE_IPC_EVENT == 1)
#include "los_event_sid.h"       /* LosEventCB (pool entity + cfg externs below) */
#endif
#include "boxes_conf.h"
#include "boxes_res_conf.h"
#ifdef LOSCFG_BASE_IPC_CONDVAR
#include "los_condvar_pri.h"     /* LosCondVarCB / OsCondVarXxx */
#endif
#include "los_memory.h"
#include "los_mux.h"
#include "los_sem.h"
#include "los_queue.h"
#include "los_task.h"
#include "los_debug.h"
#include "los_box_pri.h"
#include "syscalls.h"
#if defined(LOSCFG_BOX) && (LOSCFG_BASE_IPC_EVENT == 1)
#include "los_event_sid.h"       /* LosEventCB (event pool entity) */
#endif
#ifdef LOSCFG_SHELL
#include "los_shell.h"
#endif
#include "los_perbox_var_pri.h"

__attribute__((section(".boxA.bss"), used)) _pthread_data g_pthreadDataBoxA[LOSCFG_BOXA_TASK_LIMIT];
__attribute__((section(".boxA.data"), used)) PerboxPthreadData g_pthreadDataCbBoxA = {
    .pthreadNameNumber = 1,
    .pthreadsDataMutex = PTHREAD_MUTEX_INITIALIZER,
    .pthreadData = g_pthreadDataBoxA,
};

__attribute__((section(".boxA.data"), used)) PerboxPthreadKey g_threadKeyDataBoxA = {
    .keyLock = PTHREAD_MUTEX_INITIALIZER,
};
__attribute__((section(".boxA.data"), used)) PerboxData g_boxAData = {
    .boxId = LOS_BOXA_ID,
    .pthreadDataCb = &g_pthreadDataCbBoxA,
    .pthreadKey = &g_threadKeyDataBoxA,
};

LOS_TASK_STACK_ALIGN UINT8 g_boxaStack[LOS_BOXA_STACK_SIZE]
    __attribute__((section(".boxA.bss"), used));

LITE_OS_SEC_BOX_RESSPACE LosTaskCB     g_boxaTaskCB[LOSCFG_BOXA_TASK_LIMIT];
LITE_OS_SEC_BOX_RESSPACE LosTaskStack  g_boxaKerStack[LOSCFG_BOXA_TASK_LIMIT];
LITE_OS_SEC_BOX_RESSPACE UINTPTR       g_boxaRecycleStack[LOSCFG_BOXA_TASK_LIMIT];
LITE_OS_SEC_BOX_RESSPACE LosMuxCB      g_boxaMuxCB[LOSCFG_BOXA_MUX_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj     g_boxaMuxEntity[LOSCFG_BOXA_MUX_LIMIT];
LITE_OS_SEC_BOX_RESSPACE LosQueueCB    g_boxaQueCB[LOSCFG_BOXA_QUEUE_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj     g_boxaQueEntity[LOSCFG_BOXA_QUEUE_LIMIT];
LITE_OS_SEC_BOX_RESSPACE LosSemCB      g_boxaSemCB[LOSCFG_BOXA_SEM_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj     g_boxaSemEntity[LOSCFG_BOXA_SEM_LIMIT];
LITE_OS_SEC_BOX_RESSPACE SIdObj        g_boxaSIdPool[LOSCFG_BOXA_SID_LIMIT];
/* This box's timer pool + deferred-callback ring (2 words per item). */
LITE_OS_SEC_BOX_RESSPACE LosSwtmrCB  g_boxaSwtCB[LOSCFG_BOXA_SWT_LIMIT];
LITE_OS_SEC_BOX_RESSPACE UINTPTR     g_boxaSwtQueue[LOSCFG_BOXA_SWT_QUEUE_LEN * 2U];
LITE_OS_SEC_BOX_RESSPACE LosEventCB  g_boxaEvtCB[LOSCFG_BOXA_EVENT_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj   g_boxaEvtEntity[LOSCFG_BOXA_EVENT_LIMIT];
#ifdef LOSCFG_BASE_IPC_CONDVAR
LITE_OS_SEC_BOX_RESSPACE LosCondVarCB g_boxaCondCB[LOSCFG_BOXA_COND_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj    g_boxaCondEntity[LOSCFG_BOXA_COND_LIMIT];
#endif
#ifdef LOSCFG_BASE_IPC_SHMEM
LITE_OS_SEC_BOX_RESSPACE LosShMemCB   g_boxaShmCB[LOSCFG_BOXA_SHM_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj    g_boxaShmEntity[LOSCFG_BOXA_SHM_LIMIT];
#endif


VOID boxAEntry(VOID)
{
    /* The box heap is brought up BY the entry task (user mode). */
    UINT32 ret = LOS_MemInit((VOID *)OS_BOXA_POOL_ADDR, (UINT32)BOXA_HEAP_SIZE);
    if (ret != LOS_OK) {
        LOS_PrintStr("LOS_MemInit init Failed!\n");
        return;
    }
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
    /* Bring up this box's swtmr task (runs in box context). */
    ret = BoxSwtmrInit(LOS_BOXA_ID, 1024);
    if (ret != LOS_OK) {
        LOS_PrintStr("BoxSwtmrInit Failed!\n");
    }
#endif
    /* Demo entry: init + heartbeat, one line every 60s at the low
     * priority set in boxes_auto.cfg. The former smoke family moved to
     * the UTS usr suite by category (testsuites/sample/usr/box/); most
     * of it already had evolved twins there. */
    UINT32 ticks = 0;
    while (1) {
        if (++ticks >= 60) {            /* 60 x 1s poll = 60s */
            ticks = 0;
            LOS_PrintStr("Hello boxA!\n");
        }
        LOS_TaskDelay(1000);
    }
}
