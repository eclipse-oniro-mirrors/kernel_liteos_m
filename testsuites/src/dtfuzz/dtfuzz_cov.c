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
#include <string.h>

static uint16_t g_runStamp[DTFUZZ_MAP_SIZE]; /* per-exec edge stamps */
static uint8_t  g_virgin[DTFUZZ_MAP_SIZE];   /* cumulative seen edges */
static uint16_t g_generation;                /* 0 reserved = never stamped */
static uint32_t g_totalEdges;

void __sanitizer_cov_trace_pc(void)
{
    uint32_t pc = (uint32_t)(uintptr_t)__builtin_return_address(0);
    uint32_t idx = (pc * 2654435761u) >> (32 - DTFUZZ_MAP_BITS);
    g_runStamp[idx] = g_generation;
}

void DtfuzzCovBeginExec(void)
{
    g_generation++;
    if (g_generation == 0) {
        (void)memset(g_runStamp, 0, sizeof(g_runStamp));
        g_generation = 1;
    }
}

uint32_t DtfuzzCovCollect(void)
{
    uint32_t newEdges = 0;
    for (uint32_t i = 0; i < DTFUZZ_MAP_SIZE; i++) {
        if ((g_runStamp[i] == g_generation) && (g_virgin[i] == 0)) {
            g_virgin[i] = 1;
            newEdges++;
        }
    }
    g_totalEdges += newEdges;
    return newEdges;
}

uint32_t DtfuzzCovTotalEdges(void)
{
    return g_totalEdges;
}
