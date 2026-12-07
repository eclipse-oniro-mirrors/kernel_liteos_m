/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of the conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor that of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#ifndef _IT_LOS_TRACE_SCN_H
#define _IT_LOS_TRACE_SCN_H

#include "It_los_trace.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

/* PR1290 场景驱动批次(ItLosTrace007~063, 原编号 140~203)公共观察口径助手:
 * 帧遍历/分族计数/有序子列判定, 口径统一来自各场景设计.md §1.3/§1.4(帧区自描述):
 *   head = LOS_TraceRecordGet(); 帧数组 = (UINT8*)head + head->frameOffset;
 *   容量 = (head->totalLen - head->frameOffset) / head->frameSize;
 *   有效帧判定 eventType != 0(帧区由 memset 清零, 合法事件类型最小 0x10);
 *   时序 = eventCount 升序(EVENT_COUNT=y; Reset 不清 g_traceEventCount, 只可用相对序)。
 * 断言一律在 LOS_TraceStop() 之后(Stop 内 OsTraceFlush 同步搬空 lite 环)。 */

/* identity 通配(统计/查找不按 identity 过滤) */
#define TRACE_SCN_ID_ANY ((UINTPTR)-1)

/* core.hwiActive 断言口径: CORE_MSG=1 时逐帧断言; 关闭时帧无该字段, 断言降级为恒真(编译开关降级, scn08 公共约定) */
#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
#define TRACE_SCN_HWI_ACTIVE_IS(frame, value) ((UINT32)((frame).core.hwiActive) == (UINT32)(value))
#else
#define TRACE_SCN_HWI_ACTIVE_IS(frame, value) (TRUE)
#endif

/* Cortex-M 响应层 HWI_RESPONSE_IN/OUT 帧 identity = 外部中断号 + OS_SYS_VECTOR_CNT(16)
 * (arm_nvic.c OsIntHandle 收 IPSR vector 槽号; RISC-V PLIC 两级同号, 移植按板重核, scn05 设计 §5-2) */
#if defined(LOSCFG_CORTEX_M_NVIC) && defined(OS_SYS_VECTOR_CNT)
#define TRACE_SCN_HWI_VEC_BASE OS_SYS_VECTOR_CNT
#elif defined(LOSCFG_CORTEX_M_NVIC)
#define TRACE_SCN_HWI_VEC_BASE 16
#else
#define TRACE_SCN_HWI_VEC_BASE 0
#endif

/* tick 的响应层 vector 槽号审计口径——"tick 零噪声帧"断言按真实 vector 号:
 *  · Cortex-M: IPSR 异常槽号 15(= OS_SYS_VECTOR_CNT - 1, 板级 interrupt_config.h 同值);
 *  · 非 Cortex-M: 板级 asm/interrupt_config.h 的 OS_TICK_INT_NUM(PR1372 后 los_trace.c
 *    亦经该头取真实 tick 号过滤; 四板均在位: qemu 15/riscv_virt 7/ws63 26/hi3322 板头值)。
 *  [20261130 PR1372 修复激活暴露] 原非 Cortex-M 哨兵 0xFFFFFFFF 与 TRACE_SCN_ID_ANY 撞值——
 *  039/040/042/066 的 tick 零帧断言经助手匹配退化为"数全部响应帧", 修复激活后必假失败;
 *  无板头板回退哨兵时该哨兵与 ID_ANY 语义冲突, tick 断言不可用(须板级头重核, 见 scn05 §5-2)。 */
#if defined(LOSCFG_CORTEX_M_NVIC)
#define TRACE_SCN_TICK_VEC (TRACE_SCN_HWI_VEC_BASE - 1)
#elif defined(__has_include)
#if __has_include("asm/interrupt_config.h")
#include "asm/interrupt_config.h"
#define TRACE_SCN_TICK_VEC ((UINT32)OS_TICK_INT_NUM)
#else
#define TRACE_SCN_TICK_VEC 0xFFFFFFFF
#endif
#else
#define TRACE_SCN_TICK_VEC 0xFFFFFFFF
#endif

/* [20261130 PR1372 同步] SWTMR_DELETE 帧身份已修复为入参 swtmrId(轮换前, 与 CREATE/START/
 * STOP/EXPIRED 同轴, los_swtmr.c:925 埋点改函数入参)——原 id 轮换口径宏(20261126_0002)退役,
 * 用例对账回归裸 id; 轮换仍发生在 CB 侧, 仅帧身份口径变更 */

/* [20261130 PR1372 同步] 对象表跟踪启用板(如 qemu TRACE_OBJ_MAX_NUM=32)上 TASK 族帧
 * identity 与 curTask 携带代次掩码(trace_offline.c g_tidMask[tid]<<16, OsTraceGetMaskTid);
 * 对象表关闭板(默认 0)恒为裸 tid。掩码对裸值恒等(低 16 位), 以下宏四板通用:
 *  - TRACE_SCN_TID_OF: 取帧字段的裸 tid 侧(与用例持有的裸 tid 对账);
 *  - TraceScnIdMatch: 助手层统一匹配(TASK 族掩码比, 其余事件族按精确值)。 */
#define TRACE_SCN_TASK_MODE_FLAG 0x40 /* = los_trace_pri.h TRACE_TASK_FLAG; 复刻 TRACE_GET_MODE_FLAG(type)=type&0xFFFFFFF0 语义 */
#define TRACE_SCN_TID_MASK       0xFFFFu
#define TRACE_SCN_TID_OF(x)      ((UINT32)(x) & TRACE_SCN_TID_MASK)

/* 帧字段身份匹配: TASK 族按裸 tid 低 16 位比(掩码/裸值两态通用), 其余事件族精确值 */
STATIC INLINE BOOL TraceScnIdMatch(UINT32 type, UINTPTR frameId, UINTPTR id)
{
    if (id == TRACE_SCN_ID_ANY) {
        return TRUE;
    }
    if ((type & 0xFFFFFFF0) == TRACE_SCN_TASK_MODE_FLAG) {
        return TRACE_SCN_TID_OF(frameId) == TRACE_SCN_TID_OF(id);
    }
    return frameId == id;
}

/* 取帧数组; 返回帧基址, *frameCount 输出帧区容量 */
STATIC INLINE TraceEventFrame *TraceScnFrames(OfflineHead *head, UINT32 *frameCount)
{
    if ((head == NULL) || (frameCount == NULL)) {
        return NULL;
    }
    *frameCount = (head->totalLen - head->frameOffset) / head->frameSize;
    return (TraceEventFrame *)((UINTPTR)head + head->frameOffset);
}

/* 统计 eventType==type 且 identity==id(id==ANY 通配)的有效帧数 */
STATIC INLINE UINT32 TraceScnCount(const TraceEventFrame *frames, UINT32 frameCount,
                                   UINT32 type, UINTPTR id)
{
    UINT32 i;
    UINT32 hits = 0;

    if (frames == NULL) {
        return 0;
    }
    for (i = 0; i < frameCount; i++) {
        if (frames[i].eventType != type) {
            continue;
        }
        if (!TraceScnIdMatch(type, frames[i].identity, id)) {
            continue;
        }
        hits++;
    }
    return hits;
}

/* 统计非空帧(eventType != 0)总数 */
STATIC INLINE UINT32 TraceScnCountValid(const TraceEventFrame *frames, UINT32 frameCount)
{
    UINT32 i;
    UINT32 hits = 0;

    if (frames == NULL) {
        return 0;
    }
    for (i = 0; i < frameCount; i++) {
        if (frames[i].eventType != 0) {
            hits++;
        }
    }
    return hits;
}

/* 取第 k 个(0 起)匹配帧的物理下标; 未命中返回 -1 */
STATIC INLINE INT32 TraceScnIndex(const TraceEventFrame *frames, UINT32 frameCount,
                                  UINT32 type, UINTPTR id, UINT32 k)
{
    UINT32 i;
    UINT32 hits = 0;

    if (frames == NULL) {
        return -1;
    }
    for (i = 0; i < frameCount; i++) {
        if (frames[i].eventType != type) {
            continue;
        }
        if (!TraceScnIdMatch(type, frames[i].identity, id)) {
            continue;
        }
        if (hits == k) {
            return (INT32)i;
        }
        hits++;
    }
    return -1;
}

#if (LOSCFG_TRACE_FRAME_EVENT_COUNT == 1)
/* 时序判定: 帧 a 是否先于帧 b 入队(eventCount 升序; 环绕窗口物理序!=时间序, 以 eventCount 为准) */
STATIC INLINE BOOL TraceScnBefore(const TraceEventFrame *a, const TraceEventFrame *b)
{
    return a->eventCount < b->eventCount;
}
#else
/* EVENT_COUNT 关闭时未回绕窗口内物理序=时间序, 退化比较帧地址序 */
STATIC INLINE BOOL TraceScnBefore(const TraceEventFrame *a, const TraceEventFrame *b)
{
    return (UINTPTR)a < (UINTPTR)b;
}
#endif

/* 在 start 帧之后(时序)查找首个 eventType==type 且 identity==id 的帧, 返回物理下标; 未命中返回 -1 */
STATIC INLINE INT32 TraceScnAfter(const TraceEventFrame *frames, UINT32 frameCount,
                                  const TraceEventFrame *start, UINT32 type, UINTPTR id)
{
    UINT32 i;

    if (frames == NULL) {
        return -1;
    }
    for (i = 0; i < frameCount; i++) {
        if ((frames[i].eventType != type) || TraceScnBefore(&frames[i], start)) {
            continue;
        }
        if (!TraceScnIdMatch(type, frames[i].identity, id)) {
            continue;
        }
        return (INT32)i;
    }
    return -1;
}

/* 在 start 帧之前(时序)查找最近一个 eventType==type 且 identity==id 的帧, 返回物理下标; 未命中返回 -1
 * [20261130 分配器口径] bestfit 的 realloc 委托帧序为 ALLOC→REALLOC(TLSF 为 REALLOC→ALLOC),
 * 查"委托 ALLOC 帧"在 bestfit 上需反向找(见 It_los_trace_025) */
STATIC INLINE INT32 TraceScnPrior(const TraceEventFrame *frames, UINT32 frameCount,
                                  const TraceEventFrame *start, UINT32 type, UINTPTR id)
{
    UINT32 i;
    INT32 hit = -1;
    UINT32 maxCount = 0;

    if (frames == NULL) {
        return -1;
    }
    for (i = 0; i < frameCount; i++) {
        if ((frames[i].eventType != type) || !TraceScnBefore(&frames[i], start)) {
            continue;
        }
        if (!TraceScnIdMatch(type, frames[i].identity, id)) {
            continue;
        }
        if ((hit == -1) || (frames[i].eventCount >= maxCount)) {
            hit = (INT32)i;
            maxCount = frames[i].eventCount;
        }
    }
    return hit;
}

/* ===== 多核批次(ItLosTrace064~079, 原编号 204~221, trace_multicore 批次)公共观察口径助手 =====
 * 依据 los_trace.c SMP 实现: TRACE_LOCK 在 SMP 下走 g_traceSpin 自旋锁, 帧核心消息
 * cpuId=ArchCurrCpuid()(入队时刻取值), g_traceEventCount 锁内全局递增(跨核唯一序)。 */

/* 亲和掩码: 与内核 CPUID_TO_AFFI_MASK(cpuid)(los_percpu_pri.h:57) 同义, 测试侧自立避免引内部头 */
#define TRACE_SCN_AFFI(cpu) (0x1u << (cpu))

/* 双核 SMP 生效判定: SMP 开且核数>=2; 单核 SMP 配置与单核板一律走退化分支(设计 §4.4 双分支自适应) */
#if (LOSCFG_KERNEL_SMP == 1) && (LOSCFG_KERNEL_SMP_CORE_NUM > 1)
#define TRACE_SCN_SMP_DUALCORE 1
#else
#define TRACE_SCN_SMP_DUALCORE 0
#endif

/* core.cpuId 断言口径: CORE_MSG=1 逐帧断言; 关闭时帧无该字段, 断言降级恒真(scn08 公共约定,
 * 与 TRACE_SCN_HWI_ACTIVE_IS 同型) */
#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
#define TRACE_SCN_CPU_IS(frame, value) ((UINT32)((frame).core.cpuId) == (UINT32)(value))
#else
#define TRACE_SCN_CPU_IS(frame, value) (TRUE)
#endif

/* 取帧核归属(CORE_MSG 关闭时恒 0, 单核退化口径) */
STATIC INLINE UINT32 TraceScnCpuIdOf(const TraceEventFrame *frame)
{
#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
    return (frame == NULL) ? 0 : (UINT32)frame->core.cpuId;
#else
    (VOID)frame;
    return 0;
#endif
}

/* 统计有效帧(eventType != 0)中 cpuId==cpu 的帧数(CORE_MSG 关闭时按"cpu==0 视为全部"退化) */
STATIC INLINE UINT32 TraceScnCountCpu(const TraceEventFrame *frames, UINT32 frameCount, UINT32 cpu)
{
#if (LOSCFG_TRACE_FRAME_CORE_MSG == 1)
    UINT32 i;
    UINT32 hits = 0;

    if (frames == NULL) {
        return 0;
    }
    for (i = 0; i < frameCount; i++) {
        if ((frames[i].eventType != 0) && ((UINT32)frames[i].core.cpuId == cpu)) {
            hits++;
        }
    }
    return hits;
#else
    if ((cpu == 0) && (frames != NULL)) {
        return TraceScnCountValid(frames, frameCount);
    }
    return 0;
#endif
}

/* 有效帧按时间序输出物理下标序列(环绕窗物理序!=时间序, EVENT_COUNT=y 时按 eventCount 升序插入排序,
 * 否则按物理序=时间序); 返回有效帧数(<=orderCap), order 调用方按帧区容量分配 */
STATIC INLINE UINT32 TraceScnSortedIdx(const TraceEventFrame *frames, UINT32 frameCount,
                                       UINT32 *order, UINT32 orderCap)
{
    UINT32 i;
    UINT32 n = 0;

    if ((frames == NULL) || (order == NULL)) {
        return 0;
    }
    for (i = 0; i < frameCount; i++) {
        UINT32 j;
        if (frames[i].eventType == 0) {
            continue;
        }
        if (n >= orderCap) {
            break;
        }
        for (j = n; (j > 0) && TraceScnBefore(&frames[i], &frames[order[j - 1]]); j--) {
            order[j] = order[j - 1];
        }
        order[j] = (UINT32)i;
        n++;
    }
    return n;
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */

#endif /* _IT_LOS_TRACE_SCN_H */
