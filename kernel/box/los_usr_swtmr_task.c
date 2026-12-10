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
#include "los_swtmr_pri.h"
#include "los_event_sid.h"
#include "los_base.h"
#include "los_box_pri.h"

#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)

const CHAR g_usrSwtmrTaskName[] = "BOX_Swt_Task";

#define SWTMR_MAX_RUNNING_TICKS 10U

VOID BoxSwtmrTask(VOID)
{
    SwtmrHandlerItem item;
    UINT32 tick;

    for (;;) {
        (VOID)LOS_TaskEventRead(LOS_SWTMR_EVENT_MASK, LOS_WAIT_FOREVER);
        while (OsSwtmrHandlerItemGet(&item) == LOS_OK) {
            tick = (UINT32)OsUsrTickCountGet();
            if (item.handler != NULL) {
                item.handler(item.arg);
            }
            tick = (UINT32)OsUsrTickCountGet() - tick;
            if (tick > SWTMR_MAX_RUNNING_TICKS) {
                PRINT_ERR("BoxSwtmrTask: handler 0x%x cost too many ticks %u\n",
                          (UINT32)(UINTPTR)item.handler, tick);
            }
        }
    }
}

UINT32 BoxSwtmrInit(UINT16 boxId, UINT32 stackSize)
{
    return OsSwtmrUsrTaskInit(boxId, stackSize);
}

#endif /* LOSCFG_BOX && LOSCFG_BASE_CORE_SWTMR */
