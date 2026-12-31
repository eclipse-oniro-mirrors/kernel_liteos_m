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

#ifndef _DTFUZZ_H
#define _DTFUZZ_H

#include <stdint.h>
#include <stddef.h>

#ifndef dprintf
#define dprintf PRINTK
#endif

#ifdef __cplusplus
extern "C" {
#endif


#define DTFUZZ_MAX_LEN          256   /* max input length (bytes) */
#define DTFUZZ_MAP_BITS         13    /* coverage map: 8192 edges */
#define DTFUZZ_MAP_SIZE         (1u << DTFUZZ_MAP_BITS)
#define DTFUZZ_CORPUS_SLOTS     64    /* RAM corpus capacity */
#define DTFUZZ_EXECS_PER_TARGET 10000000
#define DTFUZZ_SECS_PER_TARGET  3600 /* declared secs, physical on the real board, compensated in engine */
#define DTFUZZ_HEARTBEAT_EVERY  4096 /* UART stats period (printing is costly) */
#define DTFUZZ_YIELD_EVERY      256   /* LOS_TaskDelay(1) period: let idle task
                                       * reclaim terminated-thread stacks etc. */

typedef int (*DtfuzzEntry)(const uint8_t *data, size_t size);

typedef struct {
    const char    *name;    /* target display name */
    DtfuzzEntry    entry;   /* fuzz entry of this target */
    const uint8_t *seed;    /* initial corpus seed (valid minimal input) */
    size_t         seedLen;
    uint32_t       maxExecs;
    uint32_t       maxSecs;  /* 0 = DTFUZZ_SECS_PER_TARGET */
} DtfuzzTarget;

static inline uint32_t DtfuzzRdU32(const uint8_t *data, size_t size, size_t off)
{
    uint32_t v = 0;
    for (size_t i = 0; i < 4; i++) {
        if ((off + i) < size) {
            v |= (uint32_t)data[off + i] << (8 * i);
        }
    }
    return v;
}

#define DTFUZZ_CASE(fn, caseName, target, layer, mod) \
    static UINT32 fn##Body(VOID) { return (UINT32)DtfuzzRunTarget(&(target)); } \
    VOID fn(VOID) { TEST_ADD_CASE(caseName, fn##Body, layer, mod, TEST_LEVEL0, TEST_FUNCTION); }

void     DtfuzzCovBeginExec(void);  /* advance generation before each exec */
uint32_t DtfuzzCovCollect(void);    /* merge run map, return NEW edge count */
uint32_t DtfuzzCovTotalEdges(void); /* cumulative unique edges */

void   DtfuzzMutSeed(uint32_t seed);
/* mutate buf[0..len) in place, splice source may be NULL; returns new len */
size_t DtfuzzHavoc(uint8_t *buf, size_t len, const uint8_t *splice, size_t spliceLen);

int  DtfuzzRunTarget(const DtfuzzTarget *t);
void DtfuzzStatsPrint(void);        /* cumulative summary before Test End */

#ifdef __cplusplus
}
#endif

#endif /* _DTFUZZ_H */
