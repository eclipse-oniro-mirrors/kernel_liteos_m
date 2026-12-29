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
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to
 *    endorse or promote products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * dtfuzz_engine.c -- 板上覆盖引导 fuzzing 主循环（mini libFuzzer/AFL）。
 *
 * 每目标流程：
 *   1. 注册种子进 RAM 语料库，先跑一遍种子建立基线覆盖
 *   2. 循环：轮选语料 → havoc 变异 → 记录触发输入 → 执行
 *      LLVMFuzzerTestOneInput → 收集覆盖 → 发现新边则输入入库
 *   3. 预算耗尽（DTFUZZ_EXECS_PER_TARGET 次 或 DTFUZZ_SECS_PER_TARGET 秒）
 *      打印目标小结，进入下一目标
 *
 * 崩溃可复现：g_lastInput 始终保存最近一次执行的输入；异常钩子
 * （LOS_RegExcHook，LOSCFG_PLATFORM_EXC 门控）在异常转储前打印
 * 目标名 + 输入 hex，串口日志即复现序列。挂死（停 tick）由看门狗
 * 复位兜底，复位前最后一条 [DTFuzz] 心跳可定位目标与进度。
 *
 * 资源纪律：引擎自身不申请内核资源；每 exec 的资源申请/回收由目标
 * 入口负责（同 exec 申请同 exec 回收，见 sample/dtfuzz 各目标）。
 */

#include "dtfuzz.h"
#include "los_config.h"
#include "los_tick.h"
#include "los_task.h"
#include "los_printf.h"
#include "los_debug.h"
#ifdef LOSCFG_PLATFORM_EXC
#include "los_exchook.h"
#endif
#include <string.h>

typedef struct {
    uint16_t len;
    uint8_t  data[DTFUZZ_MAX_LEN];
} CorpusSlot;

static CorpusSlot g_corpus[DTFUZZ_CORPUS_SLOTS];
static uint32_t g_corpusCount;
static uint32_t g_replaceCursor;             /* 语料满后的替换游标 */
static uint8_t  g_work[DTFUZZ_MAX_LEN];      /* 变异工作区 */
static uint8_t  g_lastInput[DTFUZZ_MAX_LEN]; /* 最近执行输入（崩溃留存） */
static size_t   g_lastLen;
static const char *g_curTarget = "none";
static uint32_t g_hookRegistered;
static uint32_t g_totalExecs;
static uint32_t g_totalNewInputs;

/* 异常钩子仅在 LOSCFG_PLATFORM_EXC 板上注册（qemu 等未开 EXC 的板无 exchook
 * 模块，守卫防链接缺符号；无钩子时崩溃输入由串口日志最后心跳兜底定位）。 */
#ifdef LOSCFG_PLATFORM_EXC
static void DtfuzzExcHook(EXC_TYPE excType)
{
    /* 异常上下文：仅打印，不调度不申请资源。输入 hex 即复现序列。 */
    dprintf("[DTFuzz][CRASH] target=%s exc=%d inputLen=%u input:",
            g_curTarget, (int)excType, (unsigned)g_lastLen);
    for (size_t i = 0; i < g_lastLen && i < 64; i++) { /* 64: 输入 hex 打印截断上限 */
        dprintf("%02x", g_lastInput[i]);
    }
    dprintf("\n");
}
#endif

static void CorpusAdd(const uint8_t *data, size_t len)
{
    if (len > DTFUZZ_MAX_LEN) { len = DTFUZZ_MAX_LEN; }
    uint32_t slot;
    if (g_corpusCount < DTFUZZ_CORPUS_SLOTS) {
        slot = g_corpusCount++;
    } else {
        slot = g_replaceCursor++ % DTFUZZ_CORPUS_SLOTS; /* 满则轮替 */
    }
    g_corpus[slot].len = (uint16_t)len;
    (void)memcpy(g_corpus[slot].data, data, len);
}

static uint32_t HashName(const char *s)
{
    uint32_t h = 2166136261u;
    while (*s != '\0') { h = (h ^ (uint8_t)*s++) * 16777619u; }
    return h;
}

/* 执行一次输入并收集覆盖；返回新边数。调用前须已更新 g_lastInput。
 * 入口返回非零 = 契约违约，记入 g_contractRc（主循环据此终止并报告）。 */
static int g_contractRc;
static uint32_t ExecOnce(const DtfuzzTarget *t, const uint8_t *data, size_t len)
{
    (void)memcpy(g_lastInput, data, len);
    g_lastLen = len;
    DtfuzzCovBeginExec();
    int rc = t->entry(data, len);
    if (rc != 0) { g_contractRc = rc; }
    return DtfuzzCovCollect();
}

static void ContractReport(const DtfuzzTarget *t, uint32_t execs)
{
    /* 契约违约：打印目标/轮次/返回码/触发输入 hex（复现序列） */
    dprintf("[DTFuzz][CONTRACT] target=%s exec=%u rc=%d inputLen=%u input:",
            t->name, execs, g_contractRc, (unsigned)g_lastLen);
    for (size_t i = 0; i < g_lastLen && i < 64; i++) { /* 64: 输入 hex 打印截断上限 */
        dprintf("%02x", g_lastInput[i]);
    }
    dprintf("\n");
}

int DtfuzzRunTarget(const DtfuzzTarget *t)
{
    if (t == NULL || t->entry == NULL) { return 0; }
    if (g_hookRegistered == 0) {
#ifdef LOSCFG_PLATFORM_EXC
        for (int et = EXC_REBOOT; et < EXC_TYPE_END; et++) {
            (VOID)LOS_RegExcHook((EXC_TYPE)et, DtfuzzExcHook);
        }
#endif
        g_hookRegistered = 1;
    }
    g_curTarget = t->name;
    g_contractRc = 0;
    g_corpusCount = 0;
    g_replaceCursor = 0;
    if ((t->seed != NULL) && (t->seedLen > 0)) {
        CorpusAdd(t->seed, t->seedLen);
    } else {
        static const uint8_t fallbackSeed[4] = { 0x01, 0x01, 0x02, 0x00 };
        CorpusAdd(fallbackSeed, sizeof(fallbackSeed));
    }
    DtfuzzMutSeed(0x5EED0000u ^ HashName(t->name)); /* 固定种子=可复现 */

    /* 基线：种子原样执行一次，其覆盖不计入"新发现" */
    (void)ExecOnce(t, g_corpus[0].data, g_corpus[0].len);
    if (g_contractRc != 0) {
        ContractReport(t, 0);
        return 1;
    }

    uint32_t execs = 0;
    uint32_t newInputs = 0;
    uint32_t pick = 0;
    uint32_t maxExecs = (t->maxExecs != 0) ? t->maxExecs : DTFUZZ_EXECS_PER_TARGET;
    uint32_t maxSecs = (t->maxSecs != 0) ? t->maxSecs : DTFUZZ_SECS_PER_TARGET;
    uint64_t startTick = LOS_TickCountGet();
    uint64_t budgetTicks = (uint64_t)maxSecs * LOSCFG_BASE_CORE_TICK_PER_SECOND;
#ifdef LOSCFG_PLATFORM_WS63_M
    /* WS63 板级 tick 物理周期 2 倍慢（上游声明 80M/实际 mtime 40MHz，板级代码禁改）：
     * tick 预算折半，使声明秒数 = 物理墙钟。tick 准确板（hi3322/qemu）不受影响。 */
    budgetTicks /= 2;
#endif

    while ((execs < maxExecs) &&
           ((LOS_TickCountGet() - startTick) < budgetTicks)) {
        CorpusSlot *c = &g_corpus[pick % g_corpusCount];
        CorpusSlot *s = &g_corpus[(pick + 7) % g_corpusCount]; /* 拼接源 */
        pick++;
        (void)memcpy(g_work, c->data, c->len);
        size_t len = DtfuzzHavoc(g_work, c->len, s->data, s->len);
        if (len == 0) { continue; }
        uint32_t newEdges = ExecOnce(t, g_work, len);
        execs++;
        if (g_contractRc != 0) {
            ContractReport(t, execs);
            g_totalExecs += execs;
            return 1; /* 契约违约：终止本目标，用例判失败 */
        }
        if (newEdges > 0) {
            CorpusAdd(g_work, len); /* 开辟新边的输入保留为语料 */
            newInputs++;
        }
        /* 周期让渡：idle 任务回收 terminated 线程栈等延迟资源，
         * 防止大轮数下栈/僵尸累积（旧模拟 fuzz 的 ZOMBIE 教训） */
        if ((execs % DTFUZZ_YIELD_EVERY) == 0) {
            (VOID)LOS_TaskDelay(1);
        }
        if ((execs % DTFUZZ_HEARTBEAT_EVERY) == 0) {
            dprintf("[DTFuzz] %s: execs=%u edges=%u corpus=%u new=%u\n",
                    t->name, execs, DtfuzzCovTotalEdges(), g_corpusCount, newInputs);
        }
    }
    g_totalExecs += execs;
    g_totalNewInputs += newInputs;
    dprintf("[DTFuzz] %s done: execs=%u newInputs=%u totalEdges=%u corpus=%u\n",
            t->name, execs, newInputs, DtfuzzCovTotalEdges(), g_corpusCount);
    return 0;
}

void DtfuzzStatsPrint(void)
{
    dprintf("[DTFuzz] cumulative: execs=%u newInputs=%u uniqueEdges=%u mapSize=%u\n",
            g_totalExecs, g_totalNewInputs, DtfuzzCovTotalEdges(), (unsigned)DTFUZZ_MAP_SIZE);
}
