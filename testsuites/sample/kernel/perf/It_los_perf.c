/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "osTest.h"
#include "It_los_perf.h"

CHAR g_perfTestBuf[PERF_TEST_BUF_SIZE];
CHAR g_perfTestRead[PERF_TEST_BUF_SIZE];

VOID ItSuiteLosPerf(VOID)
{
    ItLosPerf001();
#ifdef LOSCFG_PERF_SW_PMU
    ItLosPerf002();
    ItLosPerf003();
    ItLosPerf004();
    ItLosPerf005();
    ItLosPerf006();
    ItLosPerf007();
    ItLosPerf008();
    ItLosPerf009();
    ItLosPerf010();
    ItLosPerf011();
    ItLosPerf012();
    ItLosPerf013();
#endif
#ifdef LOSCFG_PERF_HW_PMU
    ItLosPerf014();
    ItLosPerf015();
    ItLosPerf016();
#if defined(LOSCFG_SHELL_LK)
    ItLosPerf017();
#endif
#endif
}

VOID PerfTestReset(VOID)
{
    LOS_PerfStop();
    (VOID)LOS_PerfDeinit();
}

static PerfConfigAttr PerfTestAttr(UINT32 type, UINT32 eventId, UINT32 period, BOOL needSample,
                                   UINT32 sampleType)
{
    PerfConfigAttr attr;

    (VOID)memset(&attr, 0, sizeof(attr));
    attr.eventsCfg.type = type;
    attr.eventsCfg.events[0].eventId = eventId;
    attr.eventsCfg.events[0].period = period;
    attr.eventsCfg.eventsNr = 1;
    attr.needSample = needSample;
    attr.sampleType = sampleType;
    return attr;
}

PerfConfigAttr PerfTestSwAttr(UINT32 eventId, UINT32 period, BOOL needSample, UINT32 sampleType)
{
    return PerfTestAttr(PERF_EVENT_TYPE_SW, eventId, period, needSample, sampleType);
}

#ifdef LOSCFG_PERF_HW_PMU
PerfConfigAttr PerfTestHwAttr(UINT32 eventId, UINT32 period, BOOL needSample, UINT32 sampleType)
{
    return PerfTestAttr(PERF_EVENT_TYPE_HW, eventId, period, needSample, sampleType);
}
#endif

UINT32 PerfTestRead(VOID)
{
    return LOS_PerfDataRead(g_perfTestRead, sizeof(g_perfTestRead));
}

UINT64 PerfTestEventCount(UINT32 pmuType)
{
    Pmu *pmu = OsPerfPmuGet(pmuType);
    PerfEvent *events = NULL;

    if (pmu == NULL) {
        return 0;
    }
    events = pmu->current[ArchCurrCpuid()];
    if (events == NULL) {
        return 0;
    }
    return events->per[0].count;
}

#ifdef LOSCFG_PERF_SW_PMU
UINT32 PerfTestSwSample(UINT32 eventType, UINT32 n, UINT64 *countDelta)
{
    UINT64 countBefore;
    UINT32 intSave;
    UINT32 len;
    UINT32 i;

    intSave = LOS_IntLock();
    countBefore = PerfTestEventCount(PERF_EVENT_TYPE_SW);
    for (i = 0; i < n; i++) {
        OsPerfHook(eventType);
    }
    if (countDelta != NULL) {
        *countDelta = PerfTestEventCount(PERF_EVENT_TYPE_SW) - countBefore;
    }
    len = LOS_PerfDataRead(g_perfTestRead, sizeof(g_perfTestRead));
    LOS_IntRestore(intSave);
    return len;
}
#endif

UINT32 PerfTestGet32(const CHAR *buf)
{
    return (UINT32)(UINT8)buf[0] | ((UINT32)(UINT8)buf[1] << 8) |
           ((UINT32)(UINT8)buf[2] << 16) | ((UINT32)(UINT8)buf[3] << 24);
}

UINT64 PerfTestGet64(const CHAR *buf)
{
    return (UINT64)PerfTestGet32(buf) | ((UINT64)PerfTestGet32(buf + sizeof(UINT32)) << 32);
}
