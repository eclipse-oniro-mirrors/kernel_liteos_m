/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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

#ifndef _IT_LOS_PERF_H
#define _IT_LOS_PERF_H

#include "osTest.h"
#include "los_perf.h"
#include "los_perf_pri.h"
#include "perf_pmu_pri.h"
#include "los_trace.h" /* trace event ids counted by the software PMU (TASK_SWITCH, ...) */

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

/* Sample buffer handed to LOS_PerfInit. It lives in BSS on purpose: the suite must not
 * allocate, otherwise the ResLeak checker that brackets every case reports a leak. */
#define PERF_TEST_BUF_SIZE          256
/* Number of software events fed to the PMU by the sampling cases. */
#define PERF_TEST_SAMPLE_NUM        8
/* Ring buffer size used by the "buffer full" case: header (20) + a few records. */
#define PERF_TEST_SMALL_BUF_SIZE    64
#define PERF_TEST_HDR_SIZE          sizeof(PerfDataHdr)
#define PERF_TEST_SECTION_ID        0x5A5A5A5A
#define PERF_TEST_SECTION_ID2       0x3C3C3C3C
/* Size of a software sample carrying taskId + eventId (PERF_RECORD_TID | PERF_RECORD_TYPE). */
#define PERF_TEST_TID_TYPE_SIZE     (sizeof(UINT32) + sizeof(UINT32))
/* Size of a software sample carrying taskId only (PERF_RECORD_TID). */
#define PERF_TEST_TID_SIZE          sizeof(UINT32)
/* Size of a hardware sample carrying cpuid + pc (PERF_RECORD_CPU | PERF_RECORD_IP). */
#define PERF_TEST_CPU_IP_SIZE       (sizeof(UINT32) + sizeof(UINT32))

extern CHAR g_perfTestBuf[PERF_TEST_BUF_SIZE];
extern CHAR g_perfTestRead[PERF_TEST_BUF_SIZE];

VOID ItLosPerf001(VOID);
VOID ItLosPerf002(VOID);
VOID ItLosPerf003(VOID);
VOID ItLosPerf004(VOID);
VOID ItLosPerf005(VOID);
VOID ItLosPerf006(VOID);
VOID ItLosPerf007(VOID);
VOID ItLosPerf008(VOID);
VOID ItLosPerf009(VOID);
VOID ItLosPerf010(VOID);
VOID ItLosPerf011(VOID);
VOID ItLosPerf012(VOID);
VOID ItLosPerf013(VOID);
VOID ItLosPerf014(VOID);
VOID ItLosPerf015(VOID);
VOID ItLosPerf016(VOID);
VOID ItLosPerf017(VOID);

/* Drive the module back to PERF_UNINIT whatever its current state: LOS_PerfStop is a no-op
 * unless perf is STARTED, LOS_PerfDeinit an error return unless it is STOPPED. */
VOID PerfTestReset(VOID);

/* Single software event (PERF_EVENT_TYPE_SW) configuration. */
PerfConfigAttr PerfTestSwAttr(UINT32 eventId, UINT32 period, BOOL needSample, UINT32 sampleType);

#ifdef LOSCFG_PERF_HW_PMU
/* Single hardware event (PERF_EVENT_TYPE_HW) configuration. */
PerfConfigAttr PerfTestHwAttr(UINT32 eventId, UINT32 period, BOOL needSample, UINT32 sampleType);
#endif

/* Read everything buffered into g_perfTestRead and return the number of bytes consumed. */
UINT32 PerfTestRead(VOID);

/* Count of the first configured event of the PMU registered under pmuType on the running core,
 * i.e. the value LOS_PerfStop prints with needSample == FALSE. Returns 0 when the PMU type is
 * not registered or nothing was attached by LOS_PerfStart. */
UINT64 PerfTestEventCount(UINT32 pmuType);

#ifdef LOSCFG_PERF_SW_PMU
/* Feed n software events to the running software PMU, then read back what they produced.
 * eventType is the trace event id the kernel hands to LOS_PERF() at its trace points
 * (TASK_SWITCH, MUX_PEND, ...), not the PERF_COUNT_SW_* id used in LOS_PerfConfig:
 * the PMU matches the hook argument against the trace id mapped from the configured event.
 * Interrupts stay masked from the first event to the read so that no kernel trace point
 * (tick -> task switch, memory allocation, mutex pend) can inject events of its own; the
 * result is therefore exactly what the n events produced. countDelta, when not NULL,
 * receives the event count growth over the same window. */
UINT32 PerfTestSwSample(UINT32 eventType, UINT32 n, UINT64 *countDelta);
#endif

/* Field access for buffered sample data. The ring buffer hands out raw bytes at arbitrary
 * offsets (a 64-bit timestamp may sit on a 4-byte boundary), so the fields are assembled
 * byte by byte instead of being cast to typed pointers. Little-endian target. */
UINT32 PerfTestGet32(const CHAR *buf);
UINT64 PerfTestGet64(const CHAR *buf);

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */

#endif /* _IT_LOS_PERF_H */
