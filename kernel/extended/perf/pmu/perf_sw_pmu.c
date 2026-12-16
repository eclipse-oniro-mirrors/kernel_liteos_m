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

#include "perf_pmu_pri.h"
#include "los_trace.h"

STATIC SwPmu g_perfSw = {{0}};

STATIC UINT32 g_traceEventMap[PERF_COUNT_SW_MAX] = {
    [PERF_COUNT_SW_TASK_SWITCH]  = TASK_SWITCH,
    [PERF_COUNT_SW_IRQ_RESPONSE] = HWI_RESPONSE_IN,
    [PERF_COUNT_SW_MEM_ALLOC]    = MEM_ALLOC,
    [PERF_COUNT_SW_MUX_PEND]     = MUX_PEND,
};

STATIC CHAR* g_eventName[PERF_COUNT_SW_MAX] = {
    [PERF_COUNT_SW_TASK_SWITCH]  = "task switch",
    [PERF_COUNT_SW_IRQ_RESPONSE] = "irq response",
    [PERF_COUNT_SW_MEM_ALLOC]    = "mem alloc",
    [PERF_COUNT_SW_MUX_PEND]     = "mux pend",
};

VOID OsPerfHook(UINT32 eventType)
{
    if (!g_perfSw.enable[ArchCurrCpuid()]) {
        return;
    }

    PerfEvent *events = g_perfSw.pmu.current[ArchCurrCpuid()];
    UINT32 eventNum = events->nr;
    UINT32 i;
    PerfRegs regs = {0};
    Event *event = NULL;

    for (i = 0; i < eventNum; i++) {
        event = &(events->per[i]);
        if (event->counter == eventType) {
            OsPerfUpdateEventCount(event, 1);
            if (event->count % event->period == 0) {
                OsPerfFetchCallerRegs(&regs);
                OsPerfHandleOverFlow(event, &regs);
            }
            return;
        }
    }
}

STATIC UINT32 OsPerfSwConfig(PerfEvent *events, const PerfEventConfig *eventsCfg)
{
    UINT32 i;
    UINT32 eventId;
    UINT32 period;
    Event *event = NULL;
    UINT32 eventNum = OS_MIN(eventsCfg->eventsNr, PERF_MAX_EVENT);

    for (i = 0; i < eventNum; i++) {
        eventId = eventsCfg->events[i].eventId;
        period = eventsCfg->events[i].period;
        if ((eventId < PERF_COUNT_SW_TASK_SWITCH) || (eventId >= PERF_COUNT_SW_MAX) ||
            (period == 0)) {
            return LOS_NOK;
        }
        event = &(events->per[i]);
        event->eventId = eventId;
        event->period = period;
        event->counter = g_traceEventMap[eventId];
    }
    events->nr = (UINT8)eventNum;
    return LOS_OK;
}

STATIC UINT32 OsPerfSwStart(PerfEvent *events, BOOL restart)
{
    (VOID)events;
    (VOID)restart;
    g_perfSw.enable[ArchCurrCpuid()] = TRUE;
    return LOS_OK;
}

STATIC UINT32 OsPerfSwStop(PerfEvent *events, BOOL update)
{
    (VOID)events;
    (VOID)update;
    g_perfSw.enable[ArchCurrCpuid()] = FALSE;
    return LOS_OK;
}

STATIC CHAR *OsPerfGetEventName(Event *event)
{
    UINT32 eventId = event->eventId;
    if (eventId < PERF_COUNT_SW_MAX) {
        return g_eventName[eventId];
    }
    return "unknown";
}

UINT32 OsSwPmuInit(VOID)
{
    g_perfSw.pmu = (Pmu) {
        .type    = PERF_EVENT_TYPE_SW,
        .config  = OsPerfSwConfig,
        .start   = OsPerfSwStart,
        .stop    = OsPerfSwStop,
        .getName = OsPerfGetEventName,
    };

    for (UINT32 cpuId = 0; cpuId < LOSCFG_KERNEL_CORE_NUM; cpuId++) {
        g_perfSw.enable[cpuId] = FALSE;
    }
    return OsPerfPmuRegister(&g_perfSw.pmu);
}

VOID OsSwPmuDeinit(VOID)
{
    OsPerfPmuRm(PERF_EVENT_TYPE_SW);
    (void)memset((void *)&g_perfSw, 0, sizeof(SwPmu));
}
