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

#include "los_perf_pri.h"
#include "los_tick.h"
#include "securec.h"
#include "perf_pmu_pri.h"
#include "perf_output_pri.h"
#ifdef LOSCFG_ARCH_RISCV32
#include "arch/pmu.h"
#endif

#ifdef LOSCFG_KERNEL_SMP
#error "perf only supports single core"
#endif

STATIC Pmu *g_pmu = NULL;
STATIC PerfCB g_perfCb = {0};
STATIC PerfEvent g_template;                /* set by LOS_PerfConfig, use as prototype */
STATIC __attribute__((aligned(PERF_EVENT_ALIGN_SIZE))) PerfEvent g_cpuEvents[LOSCFG_KERNEL_CORE_NUM];

LITE_OS_SEC_BSS SPIN_LOCK_INIT(g_perfSpin);
#define PERF_LOCK(state)       LOS_SpinLockSave(&g_perfSpin, &(state))
#define PERF_UNLOCK(state)     LOS_SpinUnlockRestore(&g_perfSpin, (state))

#if defined(LOSCFG_PERF_HW_PMU) && defined(LOSCFG_ARCH_RISCV32)
#define ISSUE_WIDTH 2
#endif

STATIC INLINE UINT64 OsPerfGetCurrTime(VOID)
{
#ifdef LOSCFG_PERF_CALC_TIME_BY_TICK
    return LOS_TickCountGet();
#else
    return LOS_SysCycleGet();
#endif
}

STATIC UINT32 OsPmuInit(VOID)
{
#ifdef LOSCFG_PERF_HW_PMU
    if (OsHwPmuInit() != LOS_OK) {
        return LOS_ERRNO_PERF_HW_INIT_ERROR;
    }
#endif

#ifdef LOSCFG_PERF_SW_PMU
    if (OsSwPmuInit() != LOS_OK) {
        return LOS_ERRNO_PERF_SW_INIT_ERROR;
    }
#endif
    return LOS_OK;
}

STATIC VOID OsPmuDeinit(VOID)
{
#ifdef LOSCFG_PERF_SW_PMU
    OsSwPmuDeinit();
#endif
#ifdef LOSCFG_PERF_HW_PMU
    OsHwPmuDeinit();
#endif
}

STATIC UINT32 OsPerfConfig(PerfEventConfig *eventsCfg)
{
    UINT32 ret;
    PerfEvent *events = &g_template;

    g_pmu = OsPerfPmuGet(eventsCfg->type);
    if (g_pmu == NULL) {
        PRINT_ERR("perf config type error %u!\n", eventsCfg->type);
        return LOS_ERRNO_PERF_INVALID_PMU;
    }

    if (eventsCfg->eventsNr == 0) {
        PRINT_ERR("perf config invalid eventNr.\n");
        return LOS_ERRNO_PERF_PMU_CONFIG_ERROR;
    }

    (VOID)memset(events, 0, sizeof(*events));

    g_pmu->type = eventsCfg->type;
    events->cntDivided = (eventsCfg->predivided == FALSE) ? FALSE : TRUE;

    ret = g_pmu->config(events, eventsCfg);
    if (ret != LOS_OK) {
        PRINT_ERR("perf config failed!\n");
        (VOID)memset(events, 0, sizeof(*events));
        return LOS_ERRNO_PERF_PMU_CONFIG_ERROR;
    }
    return LOS_OK;
}

STATIC VOID OsPerfPrintEvents(PerfEvent *events)
{
    UINT32 index;
    UINT32 eventNum = events->nr;

    for (index = 0; index < eventNum; index++) {
        Event *event = &(events->per[index]);

        /* filter out event counter with no event binded. */
        if (event->period == 0) {
            continue;
        }
        PRINT_EMG("[%s] eventType: 0x%x count: %llu\n", g_pmu->getName(event), event->eventId,
            event->count);
    }
}

#if defined(LOSCFG_PERF_HW_PMU) && defined(LOSCFG_ARCH_RISCV32)
typedef struct {
    UINT64 cycles;
    UINT64 instructions;
    UINT64 icache;
    UINT64 icacheMisses;
    UINT64 dcache;
    UINT64 dcacheMisses;
    UINT64 branches;
    UINT64 branchMisses;
    UINT64 stalledFrontend;
    UINT64 stalledBackend;
} PerfCounts;

STATIC VOID OsPerfCollectCounts(PerfEvent *events, PerfCounts *counts)
{
    UINT32 i;

    for (i = 0; i < events->nr; i++) {
        Event *event = &events->per[i];
        if (event->period == 0) {
            continue;
        }
        switch (event->eventId) {
            case RV32_PERF_HW_CYCLE:
                counts->cycles = event->count;
                break;
            case RV32_PERF_HW_INSTRET:
                counts->instructions = event->count;
                break;
            case RV32_PERF_HW_IC_ACC:
                counts->icache = event->count;
                break;
            case RV32_PERF_HW_IC_MISS:
                counts->icacheMisses = event->count;
                break;
            case RV32_PERF_HW_DC_ACC:
                counts->dcache = event->count;
                break;
            case RV32_PERF_HW_DC_MISS:
                counts->dcacheMisses = event->count;
                break;
            case RV32_PERF_HW_TOTAL_BRANCH:
                counts->branches = event->count;
                break;
            case RV32_PERF_HW_MIS_BRANCH:
                counts->branchMisses = event->count;
                break;
            case RV32_PERF_HW_FETCH_BUBBLE:
                counts->stalledFrontend = event->count;
                break;
            case RV32_PERF_HW_ISSUE_BUBBLE:
                counts->stalledBackend = event->count;
                break;
            default:
                break;
        }
    }
}

STATIC VOID OsPerfPrintRatios(PerfEvent *events)
{
    PerfCounts counts = {0};

    OsPerfCollectCounts(events, &counts);

    if (counts.cycles > 0) {
        if (counts.instructions > 0) {
            UINT64 ipcVal = (UINT64)counts.instructions * 100 / counts.cycles;
            UINT32 ipcInt = (UINT32)(ipcVal / 100);
            UINT32 ipcDec = (UINT32)(ipcVal % 100);
            PRINT_EMG("IPC:              %u.%02u\n", ipcInt, ipcDec);
        }

        if (counts.stalledFrontend > 0) {
            UINT64 stalledFeVal = (UINT64)counts.stalledFrontend * 10000 / (counts.cycles * ISSUE_WIDTH);
            UINT32 stalledFeInt = (UINT32)(stalledFeVal / 100);
            UINT32 stalledFeDec = (UINT32)(stalledFeVal % 100);
            PRINT_EMG("Stalled-Frontend: %u.%02u\n", stalledFeInt, stalledFeDec);
        }

        if (counts.stalledBackend > 0) {
            UINT64 stalledBeVal = (UINT64)counts.stalledBackend * 10000 / (counts.cycles * ISSUE_WIDTH);
            UINT32 stalledBeInt = (UINT32)(stalledBeVal / 100);
            UINT32 stalledBeDec = (UINT32)(stalledBeVal % 100);
            PRINT_EMG("Stalled-Backend:  %u.%02u\n", stalledBeInt, stalledBeDec);
        }
    }

    if (counts.icache > 0 && counts.icacheMisses > 0) {
        UINT64 missVal = (UINT64)counts.icacheMisses * 10000 / counts.icache;
        UINT32 missInt = (UINT32)(missVal / 100);
        UINT32 missDec = (UINT32)(missVal % 100);
        PRINT_EMG("I-Cache Miss:     %u.%02u\n", missInt, missDec);
    }

    if (counts.dcache > 0 && counts.dcacheMisses > 0) {
        UINT64 missVal = (UINT64)counts.dcacheMisses * 10000 / counts.dcache;
        UINT32 missInt = (UINT32)(missVal / 100);
        UINT32 missDec = (UINT32)(missVal % 100);
        PRINT_EMG("D-Cache Miss:     %u.%02u\n", missInt, missDec);
    }

    if (counts.branches > 0 && counts.branchMisses > 0) {
        UINT64 missVal = (UINT64)counts.branchMisses * 10000 / counts.branches;
        UINT32 missInt = (UINT32)(missVal / 100);
        UINT32 missDec = (UINT32)(missVal % 100);
        PRINT_EMG("Branch Miss:      %u.%02u\n", missInt, missDec);
    }
}
#endif

STATIC INLINE VOID OsPerfPrintCpuBanner(UINT32 cpuId)
{
    PRINT_EMG("perf count [core %u]:\n", cpuId);
}

STATIC VOID OsPerfPrintPerCpu(VOID)
{
    UINT32 cpuId;
    UINT32 intSave;
    PerfEvent event;

    PERF_LOCK(intSave);
    for (cpuId = 0; cpuId < LOSCFG_KERNEL_CORE_NUM; cpuId++) {
        (VOID)memcpy(&event, &g_cpuEvents[cpuId], sizeof(event));
        PERF_UNLOCK(intSave);
        OsPerfPrintCpuBanner(cpuId);
        OsPerfPrintEvents(&event);
#if defined(LOSCFG_PERF_HW_PMU) && defined(LOSCFG_ARCH_RISCV32)
        OsPerfPrintRatios(&event);
#endif
        PERF_LOCK(intSave);
    }
    PERF_UNLOCK(intSave);
}

STATIC VOID OsPerfPrintCount(VOID)
{
    OsPerfPrintPerCpu();
}

STATIC INLINE VOID OsPerfPrintTs(VOID)
{
#ifdef LOSCFG_PERF_CALC_TIME_BY_TICK
    UINT64 time = (g_perfCb.endTime - g_perfCb.startTime) * OS_SYS_US_PER_SECOND / LOSCFG_BASE_CORE_TICK_PER_SECOND;
#else
    UINT64 time = (g_perfCb.endTime - g_perfCb.startTime) * OS_SYS_US_PER_SECOND / g_sysClock;
#endif
    PRINT_EMG("time used: %llu(us)\n", time);
}

STATIC VOID OsPerfStart(VOID)
{
    UINT32 ret;
    UINT32 cpuId = ArchCurrCpuid();

    if (g_pmu == NULL) {
        PRINT_ERR("pmu not registered!\n");
        return;
    }

    if (g_perfCb.pmuStatusPerCpu[cpuId] == PERF_PMU_STARTED) {
        PRINT_ERR("percpu status err %d\n", g_perfCb.pmuStatusPerCpu[cpuId]);
        return;
    }
    g_pmu->current[cpuId] = &g_cpuEvents[cpuId];
    ret = g_pmu->start(g_pmu->current[cpuId], TRUE);
    if (ret != LOS_OK) {
        PRINT_ERR("perf start on core:%u failed, ret = 0x%x\n", cpuId, ret);
        return;
    }

    g_perfCb.pmuStatusPerCpu[cpuId] = PERF_PMU_STARTED;
}

STATIC VOID OsPerfStop(VOID)
{
    UINT32 ret;
    UINT32 cpuid = ArchCurrCpuid();

    if (g_pmu == NULL) {
        PRINT_ERR("pmu not registered!\n");
        return;
    }

    if (g_perfCb.pmuStatusPerCpu[cpuid] == PERF_PMU_STOPPED) {
        PRINT_ERR("percpu status err %d\n", g_perfCb.pmuStatusPerCpu[cpuid]);
        return;
    }

    ret = g_pmu->stop(g_pmu->current[cpuid], TRUE);
    if (ret != LOS_OK) {
        PRINT_ERR("perf stop on core:%u failed, ret = 0x%x\n", cpuid, ret);
        return;
    }

    g_perfCb.pmuStatusPerCpu[cpuid] = PERF_PMU_STOPPED;
}

STATIC UINT32 OsPerfBackTrace(UINTPTR *callChain, UINT32 maxDepth, PerfRegs *regs)
{
    UINT32 i;

    UINT32 count = ArchPerfBackTraceGet(regs->fp, regs->pc, callChain, maxDepth);
    PRINT_DEBUG("backtrace depth = %u, fp = 0x%x\n", count, regs->fp);

    for (i = 0; i < count; i++) {
        PRINT_DEBUG("ip[%u]: 0x%x\n", i, callChain[i]);
    }
    return count;
}

STATIC UINT32 OsPerfCollectData(Event *event, PerfSampleData *data, PerfRegs *regs)
{
    size_t size = 0;
    UINT32 depth;
    UINT32 sampleType = g_perfCb.sampleType;
    CHAR *p = (CHAR *)data;

    if (sampleType & PERF_RECORD_CPU) {
        *(UINT32 *)(p + size) = ArchCurrCpuid();
        size += sizeof(data->cpuid);
    }

    if (sampleType & PERF_RECORD_TID) {
        *(UINT32 *)(p + size) = LOS_CurTaskIDGet();
        size += sizeof(data->taskId);
    }

    if (sampleType & PERF_RECORD_TYPE) {
        *(UINT32 *)(p + size) = event->eventId;
        size += sizeof(data->eventId);
    }

    if (sampleType & PERF_RECORD_PERIOD) {
        *(UINT32 *)(p + size) = event->period;
        size += sizeof(data->period);
    }

    if (sampleType & PERF_RECORD_TIMESTAMP) {
        *(UINT64 *)(p + size) = OsPerfGetCurrTime();
        size += sizeof(data->time);
    }

    if (sampleType & PERF_RECORD_IP) {
        *(UINTPTR *)(p + size) = regs->pc;
        size += sizeof(data->pc);
    }

    if (sampleType & PERF_RECORD_CALLCHAIN) {
        depth = OsPerfBackTrace((UINTPTR *)(p + size + sizeof(data->callChain.ipNr)), PERF_MAX_CALLCHAIN_DEPTH, regs);
        *(UINT32 *)(p + size) = depth;
        size += sizeof(data->callChain.ipNr) + depth * sizeof(data->callChain.ip[0]);
    }

    return (UINT32)size;
}

/*
 * return TRUE if the taskId in the taskId list, return FALSE otherwise;
 * return TRUE if user haven't specified any taskId(which is supposed
 * to instrument the whole system)
 */
STATIC BOOL OsPerfTaskFilter(UINT32 taskId)
{
    UINT32 i;

    if (!g_perfCb.taskIdsNr) {
        return TRUE;
    }

    for (i = 0; i < g_perfCb.taskIdsNr; i++) {
        if (g_perfCb.taskIds[i] == taskId) {
            return TRUE;
        }
    }
    return FALSE;
}

STATIC INLINE UINT32 OsPerfParamValid(VOID)
{
    UINT32 index;
    UINT32 res = 0;

    if (g_pmu == NULL) {
        return 0;
    }
    PerfEvent *events = &g_template;
    UINT32 eventNum = events->nr;

    for (index = 0; index < eventNum; index++) {
        res |= events->per[index].period;
    }
    return res;
}

STATIC UINT32 OsPerfHdrInit(UINT32 id)
{
    PerfDataHdr head = {
        .magic      = PERF_DATA_MAGIC_WORD,
        .sampleType = g_perfCb.sampleType,
        .sectionId  = id,
        .eventType  = g_pmu->type,
        .len        = sizeof(PerfDataHdr),
    };
    return OsPerfOutPutWrite((CHAR *)&head, head.len);
}

VOID OsPerfUpdateEventCount(Event *event, UINT32 value)
{
    if (event == NULL) {
        return;
    }
    event->count += (value & 0xFFFFFFFF); /* event->count is UINT64 */
}

VOID OsPerfHandleOverFlow(Event *event, PerfRegs *regs)
{
    PerfSampleData data = {0};
    UINT32 len;
    UINT32 intSave;

    if ((g_perfCb.needSample == TRUE) && OsPerfTaskFilter(LOS_CurTaskIDGet())) {
        len = OsPerfCollectData(event, &data, regs);
        intSave = LOS_IntLock();
        if (g_perfCb.status != PERF_UNINIT) {
            (VOID)OsPerfOutPutWrite((CHAR *)&data, len);
        }
        LOS_IntRestore(intSave);
    }
}

UINT32 LOS_PerfInit(VOID *buf, UINT32 size)
{
    UINT32 ret;
    UINT32 intSave;

    PERF_LOCK(intSave);
    if (g_perfCb.status != PERF_UNINIT) {
        ret = LOS_ERRNO_PERF_STATUS_INVALID;
        goto UNLOCK;
    }

    ret = OsPerfOutPutInit(buf, size);
    if (ret != LOS_OK) {
        ret = LOS_ERRNO_PERF_BUF_ERROR;
        goto UNLOCK;
    }

    ret = OsPmuInit();
    if (ret != LOS_OK) {
        OsPerfOutPutDeinit();
        goto UNLOCK;
    }
    g_perfCb.status = PERF_STOPED;

UNLOCK:
    PERF_UNLOCK(intSave);
    return ret;
}

UINT32 LOS_PerfConfig(PerfConfigAttr *attr)
{
    UINT32 ret;
    UINT32 intSave;

    if (attr == NULL) {
        return LOS_ERRNO_PERF_CONFIG_NULL;
    }

    PERF_LOCK(intSave);
    if (g_perfCb.status != PERF_STOPED) {
        ret = LOS_ERRNO_PERF_STATUS_INVALID;
        PRINT_ERR("perf config status error : 0x%x\n", g_perfCb.status);
        goto PERF_CONFIG_ERROR;
    }

    g_pmu = NULL;

    g_perfCb.needSample = (attr->needSample == FALSE) ? FALSE : TRUE;
    g_perfCb.taskFilterEnable = (attr->taskFilterEnable == FALSE) ? FALSE : TRUE;
    g_perfCb.sampleType = attr->sampleType;

    if (attr->taskFilterEnable != FALSE) {
        g_perfCb.taskIdsNr = (UINT8)OS_MIN(attr->taskIdsNr, PERF_MAX_FILTER_TSKS);
        if (memcpy_s(g_perfCb.taskIds, PERF_MAX_FILTER_TSKS * sizeof(UINT32), attr->taskIds,
                     g_perfCb.taskIdsNr * sizeof(UINT32)) != EOK) {
            ret = LOS_ERRNO_PERF_CONFIG_TASK_FILTER_ERROR;
            PRINT_ERR("In %s At line:%d execute memcpy_s error\n", __FUNCTION__, __LINE__);
            goto PERF_CONFIG_ERROR;
        }
    }
    ret = OsPerfConfig(&attr->eventsCfg);
PERF_CONFIG_ERROR:
    PERF_UNLOCK(intSave);
    return ret;
}

STATIC VOID OsPerfEventAttach(VOID)
{
    UINT32 idx;
    PerfEvent *events = NULL;

    for (idx = 0; idx < LOSCFG_KERNEL_CORE_NUM; idx++) {
        events = &g_cpuEvents[idx];
        (VOID)memcpy(events, &g_template, sizeof(PerfEvent));
    }
}

VOID LOS_PerfStart(UINT32 sectionId)
{
    UINT32 intSave;
    UINT32 ret;

    if (OS_INT_ACTIVE) {
        PRINT_ERR("perf start cannot use in interrupt\n");
        return;
    }

    PERF_LOCK(intSave);
    if (g_perfCb.status != PERF_STOPED) {
        PRINT_ERR("perf start status error : 0x%x\n", g_perfCb.status);
        goto PERF_START_ERROR;
    }

    if (!OsPerfParamValid()) {
        PRINT_ERR("forgot call `LOS_Config(...)` before instrumenting?\n");
        goto PERF_START_ERROR;
    }

    if (g_perfCb.needSample == TRUE) {
        ret = OsPerfHdrInit(sectionId); /* section header init */
        if (ret != LOS_OK) {
            PRINT_ERR("perf hdr init error 0x%x\n", ret);
            goto PERF_START_ERROR;
        }
    }

    OsPerfEventAttach();

    g_perfCb.status = PERF_STARTING;

    OsPerfStart();

    g_perfCb.status = PERF_STARTED;
    g_perfCb.startTime = OsPerfGetCurrTime();
PERF_START_ERROR:
    PERF_UNLOCK(intSave);
    return;
}

VOID LOS_PerfStop(VOID)
{
    UINT32 intSave;

    if (OS_INT_ACTIVE) {
        PRINT_ERR("perf stop cannot use in interrupt\n");
        return;
    }

    PERF_LOCK(intSave);
    if (g_perfCb.status != PERF_STARTED) {
        PRINT_ERR("perf stop status error : 0x%x\n", g_perfCb.status);
        goto PERF_STOP_ERROR;
    }
    g_perfCb.status = PERF_STOPPING;

    OsPerfStop();

    OsPerfOutPutFlush();

    PERF_UNLOCK(intSave);
    if (g_perfCb.needSample == FALSE) {
        OsPerfPrintCount();
    }
    PERF_LOCK(intSave);
    g_perfCb.status = PERF_STOPED;
    g_perfCb.endTime = OsPerfGetCurrTime();
    OsPerfPrintTs();

PERF_STOP_ERROR:
    PERF_UNLOCK(intSave);
    return;
}

UINT32 LOS_PerfDataRead(CHAR *dest, UINT32 size)
{
    return OsPerfOutPutRead(dest, size);
}

VOID LOS_PerfNotifyHookReg(const PERF_BUF_NOTIFY_HOOK func)
{
    OsPerfNotifyHookReg(func);
}

VOID LOS_PerfFlushHookReg(const PERF_BUF_FLUSH_HOOK func)
{
    OsPerfFlushHookReg(func);
}

VOID OsPerfSetIrqRegs(UINTPTR pc, UINTPTR fp)
{
    LosTaskCB *runTask = (LosTaskCB *)ArchCurrTaskGet();
    if (runTask == NULL) {
        return;
    }
    runTask->pc = pc;
    runTask->fp = fp;
}

UINT32 LOS_PerfDeinit(VOID)
{
    UINT32 ret = LOS_OK;
    UINT32 intSave;

    PERF_LOCK(intSave);
    if (g_perfCb.status != PERF_STOPED) {
        ret = LOS_ERRNO_PERF_STATUS_INVALID;
        goto OUT;
    }
    OsPerfOutPutDeinit();
    OsPmuDeinit();
    g_pmu = NULL;
    (VOID)memset(&g_perfCb, 0, sizeof(g_perfCb));
    (VOID)memset(&g_template, 0, sizeof(g_template));
    (VOID)memset(g_cpuEvents, 0, sizeof(g_cpuEvents));
    g_perfCb.status = PERF_UNINIT;

OUT:
    PERF_UNLOCK(intSave);
    return ret;
}
