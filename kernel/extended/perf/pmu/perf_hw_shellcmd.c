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

#include "los_task_pri.h"
#include "los_perf.h"
#include "los_memory.h"
#include "los_debug.h"
#ifdef LOSCFG_SHELL
#include <stdlib.h>
#include "shcmd.h"
#endif

#define PERF_BUFFER_SIZE 0x1000

/*
 * Default sampling period of the CPU cycle event, in cycles. The counters are only
 * checked in the tick interrupt, so the period must exceed the cycles of one tick
 * (about 0x4c000 at 32 MHz with a 100 Hz tick). With a shorter period the counter
 * overflows between two ticks and the driver reports the event as too frequent
 * on every tick.
 */
#define PERF_DEFAULT_CPU_CYCLES_PERIOD 0x60000

/* Sample buffer passed to LOS_PerfInit. Perf writes to it until LOS_PerfDeinit,
 * so it is released in OsPerfDataDump() instead of right after the start. */
STATIC CHAR *g_perfBuf = NULL;

STATIC VOID printPerfData(const CHAR *data, UINT32 len)
{
    UINT32 intSave;
    SCHEDULER_LOCK(intSave);
    PRINTK("\n--- PERF DATA START ---\n");
    for (UINT32 i = 0; i < len; i++) {
        /* data[i] is a signed char here: without the cast every byte >= 0x80 is printed
         * as eight hex digits (0xef -> ffffffef) and the dump cannot be decoded. */
        PRINTK("%02x", (UINT8)data[i]);
    }
    PRINTK("\n--- PERF DATA END ---\n");
    SCHEDULER_UNLOCK(intSave);
}

VOID OsPerfHwPmuStart(UINT32 cyclesPeriod)
{
    UINT32 ret;
    PerfConfigAttr config = {
        .eventsCfg =
            {
                .type = PERF_EVENT_TYPE_HW,
                .events =
                    {
                        {PERF_COUNT_HW_CPU_CYCLES, cyclesPeriod},
                        {PERF_COUNT_HW_DCACHE_REFERENCES, 0xFFFF},
                        {PERF_COUNT_HW_DCACHE_MISSES, 0xFFFF},
                    },
                .eventsNr = 3,
                .predivided = FALSE,
            },
        .sampleType = PERF_RECORD_IP | PERF_RECORD_CALLCHAIN | PERF_RECORD_CPU,
        .needSample = TRUE,
    };

    g_perfBuf = (CHAR *)LOS_MemAlloc(m_aucSysMem0, PERF_BUFFER_SIZE);
    LOS_PerfInit(g_perfBuf, PERF_BUFFER_SIZE);
    ret = LOS_PerfConfig(&config);
    if (ret != LOS_OK) {
        PRINTK("perf config error!\r\n");
    }
    LOS_PerfStart(0);
}

VOID OsPerfDataDump(VOID)
{
    CHAR *buf = (CHAR *)LOS_MemAlloc(m_aucSysMem0, PERF_BUFFER_SIZE);
    UINT32 realLen = LOS_PerfDataRead(buf, PERF_BUFFER_SIZE);
    printPerfData(buf, realLen);
    LOS_PerfDeinit();
    LOS_MemFree(m_aucSysMem0, buf);
    LOS_MemFree(m_aucSysMem0, g_perfBuf);
    g_perfBuf = NULL;
}
#ifdef LOSCFG_SHELL
/* perfstart [cycles_period]: the optional argument is the sampling period of the
 * CPU cycle event (accepted by strtoul, e.g. 0x60000 or 393216). */
STATIC UINT32 OsShellCmdPerfStart(UINT32 argc, const CHAR **argv)
{
    UINT32 cyclesPeriod = PERF_DEFAULT_CPU_CYCLES_PERIOD;

    if (argc > 1) {
        PRINTK("\nUsage: perfstart [cycles_period]\n");
        PRINTK("cycles_period is the sampling period of the CPU cycle event, default 0x%x\n",
               PERF_DEFAULT_CPU_CYCLES_PERIOD);
        return OS_ERROR;
    }
    if (argc == 1) {
        cyclesPeriod = (UINT32)strtoul(argv[0], NULL, 0);
    }
    OsPerfHwPmuStart(cyclesPeriod);
    return LOS_OK;
}

SHELLCMD_ENTRY(perfstart_shellcmd, CMD_TYPE_EX, "perfstart", 1, (CmdCallBackFunc)OsShellCmdPerfStart);
SHELLCMD_ENTRY(perfstop_shellcmd, CMD_TYPE_EX, "perfstop", 0, (CmdCallBackFunc)LOS_PerfStop);
SHELLCMD_ENTRY(perfdump_shellcmd, CMD_TYPE_EX, "perfdump", 0, (CmdCallBackFunc)OsPerfDataDump);
#endif
