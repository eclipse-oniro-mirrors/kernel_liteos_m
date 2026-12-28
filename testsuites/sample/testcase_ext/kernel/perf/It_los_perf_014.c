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

/* Cycle / general counter period bounds of arch/perf.h. */
#define PERF_TEST_HW_CYCLE_PERIOD   0x60000 /* perfstart default */
#define PERF_TEST_HW_EVENT_PERIOD   0xFFFF

/* cycles, dcache accesses and dcache misses: the configuration of the perfstart command. */
static PerfConfigAttr PerfTestHwProductAttr(BOOL needSample)
{
    PerfConfigAttr attr;

    (VOID)memset(&attr, 0, sizeof(attr));
    attr.eventsCfg.type = PERF_EVENT_TYPE_HW;
    attr.eventsCfg.events[0].eventId = PERF_COUNT_HW_CPU_CYCLES;
    attr.eventsCfg.events[0].period = PERF_TEST_HW_CYCLE_PERIOD;
    attr.eventsCfg.events[1].eventId = PERF_COUNT_HW_DCACHE_REFERENCES;
    attr.eventsCfg.events[1].period = PERF_TEST_HW_EVENT_PERIOD;
    attr.eventsCfg.events[2].eventId = PERF_COUNT_HW_DCACHE_MISSES;
    attr.eventsCfg.events[2].period = PERF_TEST_HW_EVENT_PERIOD;
    attr.eventsCfg.eventsNr = 3;
    attr.needSample = needSample;
    attr.sampleType = PERF_RECORD_CPU | PERF_RECORD_IP;
    return attr;
}

/*
 * @tc.name      ItLosPerf014
 * @tc.desc      verify hardware PMU registration and LOS_PerfConfig validation on the wearable board:
 *               PMU registered at init and shared with raw events, product configuration and
 *               instructions accepted, out-of-range periods rejected, out-of-range event id
 *               leaving nothing to start with, invalid raw code rejected
 * @tc.coverage branch: perf_pmu.c OsPerfPmuGet / perf_hw_pmu.c OsPerfHwPeriodValid /
 *                     OsPerfHwPreConfigEvents
 */
static UINT32 Testcase(VOID)
{
    UINT32 intSave;
    UINT32 len;
    UINT32 ret;
    Pmu *hwPmu = NULL;
    const UINT32 sampleType = PERF_RECORD_CPU | PERF_RECORD_IP;
    PerfConfigAttr attr = PerfTestHwAttr(PERF_COUNT_HW_CPU_CYCLES, PERF_TEST_HW_CYCLE_PERIOD, TRUE,
                                          sampleType);

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: the hardware PMU is registered by init, raw events are served by it as well */
    hwPmu = OsPerfPmuGet(PERF_EVENT_TYPE_HW);
    ICUNIT_GOTO_NOT_EQUAL(hwPmu, NULL, hwPmu, EXIT);
    ICUNIT_GOTO_EQUAL(OsPerfPmuGet(PERF_EVENT_TYPE_RAW) == hwPmu, 1, hwPmu, EXIT);

    /* F-Pos: the perfstart configuration */
    attr = PerfTestHwProductAttr(TRUE);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Pos: instruction count event */
    attr = PerfTestHwAttr(PERF_COUNT_HW_INSTRUCTIONS, PERF_TEST_HW_EVENT_PERIOD, FALSE, 0);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Inv: cycle period 0 and at the lower bound */
    attr = PerfTestHwAttr(PERF_COUNT_HW_CPU_CYCLES, 0, FALSE, 0);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_PMU_CONFIG_ERROR, ret, EXIT);
    attr = PerfTestHwAttr(PERF_COUNT_HW_CPU_CYCLES, CYCLE_PERIOD_LOWER_BOUND, FALSE, 0);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_PMU_CONFIG_ERROR, ret, EXIT);

    /* F-Inv: general counter period at the lower bound */
    attr = PerfTestHwAttr(PERF_COUNT_HW_INSTRUCTIONS, EVENT_PERIOD_LOWER_BOUND, FALSE, 0);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_PMU_CONFIG_ERROR, ret, EXIT);

    /* F-Inv: event id out of range: whatever the driver's map function reports, no usable
     * event is left and LOS_PerfStart is refused */
    attr = PerfTestHwAttr(PERF_COUNT_HW_MAX, PERF_TEST_HW_EVENT_PERIOD, TRUE, sampleType);
    (VOID)LOS_PerfConfig(&attr);
    intSave = LOS_IntLock();
    LOS_PerfStart(PERF_TEST_SECTION_ID);
    len = PerfTestRead();
    LOS_IntRestore(intSave);
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    /* F-Inv: raw event with an invalid code */
    attr = PerfTestHwAttr(PERF_HW_INVALID_EVENT_TYPE, PERF_TEST_HW_EVENT_PERIOD, FALSE, 0);
    attr.eventsCfg.type = PERF_EVENT_TYPE_RAW;
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_PMU_CONFIG_ERROR, ret, EXIT);

    /* F-Pos: a valid config is accepted afterwards */
    attr = PerfTestHwAttr(PERF_COUNT_HW_CPU_CYCLES, PERF_TEST_HW_CYCLE_PERIOD, FALSE, 0);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf014(VOID)
{
    TEST_ADD_CASE("ItLosPerf014", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}

#else /* LOSCFG_PERF_HW_PMU */

VOID ItLosPerf014(VOID)
{
}

#endif /* LOSCFG_PERF_HW_PMU */
