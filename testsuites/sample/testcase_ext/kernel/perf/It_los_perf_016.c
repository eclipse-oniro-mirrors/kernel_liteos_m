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

/*
 * @tc.name      ItLosPerf016
 * @tc.desc      verify hardware sampling on the wearable board: with a small cpu cycle period the
 *               tick-side counter check (RISC-V has no PMU overflow interrupt) records
 *               samples behind the section header, each with cpuid and pc of the
 *               interrupted context
 * @tc.coverage branch: perf_hw_pmu.c OsPerfHwPmuHandleOverflow / los_tick.c OsTickHandler
 */
static UINT32 Testcase(VOID)
{
    UINT32 len;
    UINT32 ret;
    UINT32 i;
    UINT32 off;
    UINT32 sampleLen;
    const UINT32 sampleType = PERF_RECORD_CPU | PERF_RECORD_IP;
    /* 2048 cycles: far below the cycles of a tick, so every tick finds an overflow. */
    PerfConfigAttr attr = PerfTestHwAttr(PERF_COUNT_HW_CPU_CYCLES, 0x800, TRUE, sampleType);

    ret = LOS_PerfInit(g_perfTestBuf, PERF_TEST_BUF_SIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_PerfStart(PERF_TEST_SECTION_ID);
    (VOID)LOS_TaskDelay(2);
    LOS_PerfStop();
    len = PerfTestRead();

    /* F-Pos: section header for the hardware event type */
    ICUNIT_GOTO_WITHIN_EQUAL(len, PERF_TEST_HDR_SIZE, PERF_TEST_BUF_SIZE, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead), PERF_DATA_MAGIC_WORD, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead + sizeof(UINT32)), PERF_EVENT_TYPE_HW, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead + 3 * sizeof(UINT32)), sampleType, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead + 4 * sizeof(UINT32)), PERF_TEST_SECTION_ID, len, EXIT);

    /* F-Pos: at least one sample, samples are cpuid + pc records */
    ICUNIT_GOTO_NOT_EQUAL(len, PERF_TEST_HDR_SIZE, len, EXIT);
    sampleLen = len - PERF_TEST_HDR_SIZE;
    ICUNIT_GOTO_EQUAL(sampleLen % PERF_TEST_CPU_IP_SIZE, 0, sampleLen, EXIT);
    for (i = 0; i < sampleLen / PERF_TEST_CPU_IP_SIZE; i++) {
        off = PERF_TEST_HDR_SIZE + i * PERF_TEST_CPU_IP_SIZE;
        ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead + off), ArchCurrCpuid(), i, EXIT);
        /* pc of the interrupted context */
        ICUNIT_GOTO_NOT_EQUAL(PerfTestGet32(g_perfTestRead + off + sizeof(UINT32)), 0, i, EXIT);
    }

    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf016(VOID)
{
    TEST_ADD_CASE("ItLosPerf016", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL2, TEST_FUNCTION);
}

#else /* LOSCFG_PERF_HW_PMU */

VOID ItLosPerf016(VOID)
{
}

#endif /* LOSCFG_PERF_HW_PMU */
