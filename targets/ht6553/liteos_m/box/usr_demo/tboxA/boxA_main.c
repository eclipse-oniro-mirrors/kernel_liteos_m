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

#if defined(LOSCFG_BOX) && (LOSCFG_BASE_IPC_EVENT == 1)
#include "los_event_sid.h"   /* LosEventCB: must precede boxes_res_conf.h */
#endif
#include "boxes_conf.h"
#include "boxes_res_conf.h"
#include "los_memory.h"
#include "los_debug.h"
#include "syscalls.h"
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
#include "los_swtmr_usr_pri.h"   /* BoxSwtmrInit */
#endif

/* Per-box resource tables, referenced by boxes_auto.cfg. */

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
/* Timer pool + deferred-callback ring (holds SwtmrHandlerItem, 2 words each). */
LITE_OS_SEC_BOX_RESSPACE LosSwtmrCB  g_boxaSwtCB[LOSCFG_BOXA_SWT_LIMIT];
LITE_OS_SEC_BOX_RESSPACE UINTPTR     g_boxaSwtQueue[LOSCFG_BOXA_SWT_QUEUE_LEN * 2U];
LITE_OS_SEC_BOX_RESSPACE LosEventCB  g_boxaEvtCB[LOSCFG_BOXA_EVENT_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj   g_boxaEvtEntity[LOSCFG_BOXA_EVENT_LIMIT];
#ifdef LOSCFG_BASE_IPC_CONDVAR
LITE_OS_SEC_BOX_RESSPACE LosCondVarCB g_boxaCondCB[LOSCFG_BOXA_COND_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj   g_boxaCondEntity[LOSCFG_BOXA_COND_LIMIT];
#endif

#ifdef LOSCFG_SHELL
/* "shell" demo case. */
STATIC __attribute__((unused)) UINT32 OsShellCmdTest(UINT32 argc, const CHAR **argv)
{
    PRINTK("OsShellCmdTest: boxA\n");
    return 0;
}
#endif

VOID boxAEntry(VOID)
{
    /* Box heap is brought up BY the entry task (user mode); a restart re-registers it. */
    UINT32 ret = LOS_MemInit((VOID *)OS_BOXA_POOL_ADDR, (UINT32)BOXA_HEAP_SIZE);
    if (ret != LOS_OK) {
        LOS_PrintStr("LOS_MemInit init Failed!\n");
        return;
    }
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
    /* Bring up this box's swtmr task in box context (routes into this box's pools). */
    ret = BoxSwtmrInit(LOS_BOXA_ID, 1024);
    if (ret != LOS_OK) {
        LOS_PrintStr("BoxSwtmrInit Failed!\n");
    }
#endif
    /* Demo entry: init + heartbeat, one line every 60s at the low priority
     * set in boxes_auto.cfg. */
    UINT32 ticks = 0;
    while (1) {
        if (++ticks >= 60) {            /* 60 x 1s poll = 60s */
            ticks = 0;
            LOS_PrintStr("Hello boxA!\n");
        }
        LOS_TaskDelay(1000);
    }
}
