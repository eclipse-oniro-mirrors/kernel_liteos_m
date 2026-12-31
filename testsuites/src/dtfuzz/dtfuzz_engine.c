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
static uint32_t g_replaceCursor;
static uint8_t  g_work[DTFUZZ_MAX_LEN];
static uint8_t  g_lastInput[DTFUZZ_MAX_LEN];
static size_t   g_lastLen;
static const char *g_curTarget = "none";
static uint32_t g_hookRegistered;
static uint32_t g_totalExecs;
static uint32_t g_totalNewInputs;

#ifdef LOSCFG_PLATFORM_EXC
static void DtfuzzExcHook(EXC_TYPE excType)
{
    dprintf("[DTFuzz][CRASH] target=%s exc=%d inputLen=%u input:",
            g_curTarget, (int)excType, (unsigned)g_lastLen);
    for (size_t i = 0; i < g_lastLen && i < 64; i++) {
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
        slot = g_replaceCursor++ % DTFUZZ_CORPUS_SLOTS;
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
    dprintf("[DTFuzz][CONTRACT] target=%s exec=%u rc=%d inputLen=%u input:",
            t->name, execs, g_contractRc, (unsigned)g_lastLen);
    for (size_t i = 0; i < g_lastLen && i < 64; i++) {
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
    DtfuzzMutSeed(0x5EED0000u ^ HashName(t->name));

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
    budgetTicks /= 2;
#endif

    while ((execs < maxExecs) &&
           ((LOS_TickCountGet() - startTick) < budgetTicks)) {
        CorpusSlot *c = &g_corpus[pick % g_corpusCount];
        CorpusSlot *s = &g_corpus[(pick + 7) % g_corpusCount];
        pick++;
        (void)memcpy(g_work, c->data, c->len);
        size_t len = DtfuzzHavoc(g_work, c->len, s->data, s->len);
        if (len == 0) { continue; }
        uint32_t newEdges = ExecOnce(t, g_work, len);
        execs++;
        if (g_contractRc != 0) {
            ContractReport(t, execs);
            g_totalExecs += execs;
            return 1;
        }
        if (newEdges > 0) {
            CorpusAdd(g_work, len);
            newInputs++;
        }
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
