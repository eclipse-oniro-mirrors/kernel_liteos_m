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

#ifdef LOSCFG_PERF_HW_PMU

/* Same events as the perfstart command, with sampling off: LOS_PerfStop prints the counts.
 * The cycle period is the perfstart default: the counters are only checked in the tick
 * interrupt, so a shorter one makes the driver report the event as too frequent every tick. */
static PerfConfigAttr PerfTestHwCountAttr(VOID)
{
    PerfConfigAttr attr;

    (VOID)memset(&attr, 0, sizeof(attr));
    attr.eventsCfg.type = PERF_EVENT_TYPE_HW;
    attr.eventsCfg.events[0].eventId = PERF_COUNT_HW_CPU_CYCLES;
    attr.eventsCfg.events[0].period = 0x60000;
    attr.eventsCfg.events[1].eventId = PERF_COUNT_HW_DCACHE_REFERENCES;
    attr.eventsCfg.events[1].period = 0xFFFF;
    attr.eventsCfg.events[2].eventId = PERF_COUNT_HW_DCACHE_MISSES;
    attr.eventsCfg.events[2].period = 0xFFFF;
    attr.eventsCfg.eventsNr = 3;
    attr.needSample = FALSE;
    return attr;
}

/* Keep the cpu busy for a while; the accumulator is volatile so the loop is not removed. */
static VOID PerfTestBusyLoop(UINT32 iterations)
{
    volatile UINT32 accumulator = 0;
    UINT32 i;

    for (i = 0; i < iterations; i++) {
        accumulator += i;
    }
    (VOID)accumulator;
}

/*
 * @tc.name      ItLosPerf015
 * @tc.desc      verify hardware event counting on the wearable board without sampling: the configured
 *               events are attached at start, cpu cycles are counted over a busy loop and a
 *               tick, and a restart after a stop counts again
 * @tc.coverage interface: LOS_PerfStart / LOS_PerfStop (PERF_EVENT_TYPE_HW)
 * @tc.coverage branch: perf_hw_pmu.c OsPerfHwStart / OsPerfHwStop / OsPerfHwReadAllCounter
 */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT64 cycles;
    Pmu *hwPmu = NULL;
    PerfEvent *events = NULL;
    PerfConfigAttr attr = PerfTestHwCountAttr();

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Inv: nothing attached before the first start */
    ICUNIT_GOTO_EQUAL(PerfTestEventCount(PERF_EVENT_TYPE_HW), 0, PERF_TEST_SAMPLE_NUM, EXIT);

    /* F-Pos: cycles are counted while started */
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    hwPmu = OsPerfPmuGet(PERF_EVENT_TYPE_HW);
    ICUNIT_GOTO_NOT_EQUAL(hwPmu, NULL, hwPmu, EXIT);
    events = hwPmu->current[ArchCurrCpuid()];
    ICUNIT_GOTO_NOT_EQUAL(events, NULL, events, EXIT);
    ICUNIT_GOTO_EQUAL(events->nr, 3, events->nr, EXIT); /* cycles, dcache, dcache misses */
    PerfTestBusyLoop(200000);
    (VOID)LOS_TaskDelay(1); /* one tick of OsPerfCheckEventCount */
    LOS_PerfStop();
    cycles = PerfTestEventCount(PERF_EVENT_TYPE_HW);
    ICUNIT_GOTO_NOT_EQUAL(cycles, 0, cycles, EXIT);

    /* F-Pos: restart after a stop counts afresh */
    LOS_PerfStart(PERF_TEST_SECTION_ID2);
    PerfTestBusyLoop(200000);
    LOS_PerfStop();
    ICUNIT_GOTO_NOT_EQUAL(PerfTestEventCount(PERF_EVENT_TYPE_HW), 0, PERF_TEST_SAMPLE_NUM, EXIT);

    /* F-Inv: nothing counted once stopped and the counters keep their last value */
    cycles = PerfTestEventCount(PERF_EVENT_TYPE_HW);
    PerfTestBusyLoop(200000);
    ICUNIT_GOTO_EQUAL(PerfTestEventCount(PERF_EVENT_TYPE_HW), cycles, cycles, EXIT);

    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf015(VOID)
{
    TEST_ADD_CASE("ItLosPerf015", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}

#else /* LOSCFG_PERF_HW_PMU */

VOID ItLosPerf015(VOID)
{
}

#endif /* LOSCFG_PERF_HW_PMU */
