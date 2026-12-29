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

/* it_driver_timer.h — timer 驱动域自持头（2026-11-14 自 It_mcs_drv.h 拆分，域间解耦） */
#ifndef _IT_DRIVER_TIMER_H_
#define _IT_DRIVER_TIMER_H_

#include "osTest.h"
#include <stdint.h>
#include <string.h>
#include "los_compiler.h"
#include "los_debug.h"
#include "los_task.h"

#ifdef LOSCFG_MCS_TIMER
#include "timer.h"

#define IT_TIMER_US_PER_TICK \
    (1000000ULL / LOSCFG_BASE_CORE_TICK_PER_SECOND)

/* irq-mode expiry recorder: the callback runs in ISR context */
typedef struct {
    timerDevice *dev;
    volatile uint32_t count;
} ItDriverTimerCtx;

static inline void ItDriverTimerCb(void *arg)
{
    ItDriverTimerCtx *c = (ItDriverTimerCtx *)arg;

    c->count++;
}

/* wait until ctx->count reaches want or timeoutMs elapses; 0 on hit */
static inline int ItDriverTimerWaitCount(ItDriverTimerCtx *c, uint32_t want,
                                         uint32_t timeoutMs)
{
    uint32_t waited = 0;

    while (c->count < want) {
        if (waited >= timeoutMs) {
            return -1;
        }
        LOS_TaskDelay(1);
        waited += (uint32_t)(IT_TIMER_US_PER_TICK / 1000ULL) + 1;
    }
    return 0;
}

/* 域聚合 */
VOID ItDriverTimerSuite(VOID);
/* 用例（功能 201-211） */
VOID ItDriverTimer201(VOID);
VOID ItDriverTimer202(VOID);
VOID ItDriverTimer203(VOID);
VOID ItDriverTimer204(VOID);
VOID ItDriverTimer205(VOID);
VOID ItDriverTimer206(VOID);
VOID ItDriverTimer207(VOID);
VOID ItDriverTimer208(VOID);
VOID ItDriverTimer209(VOID);
VOID ItDriverTimer210(VOID);
VOID ItDriverTimer211(VOID);
#endif /* LOSCFG_MCS_TIMER */
#endif
