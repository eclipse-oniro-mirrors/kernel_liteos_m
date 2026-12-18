/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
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
 *    endorse or promote products derived from this software without specific prior written
 *    permission.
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
 * dtfuzz_cov.c -- GCC -fsanitize-coverage=trace-pc coverage runtime.
 *
 * 插桩侧（kernel/base 等被测模块）每个基本块入口被 GCC 注入
 * __sanitizer_cov_trace_pc 调用。本文件实现该回调并维护 AFL 式反馈：
 *   - g_runStamp[idx] = 当前世代号  → 本次 exec 触达的边（免 memset：
 *     世代号递增即逻辑清空，u16 回绕时才物理清一次）
 *   - g_virgin[idx]               → 历史累计触达过的边
 *   - 新边 = 本次触达 && 历史未见  → 引擎据此保留变异输入进语料库
 *
 * 约束（铁律）：
 *   - 回调会在中断上下文被触发（被测模块含 tick/调度路径），实现必须
 *     无锁、IRQ 安全：仅做一次乘法哈希 + u16 幂等存储，无读改写竞争。
 *   - 回调内禁止调用任何被插桩函数（否则无限递归）：本文件与引擎
 *     其余部分均不施加 trace-pc 插桩（BUILD.gn 仅对 kernel/base 施加）。
 *   - 哈希用 Knuth 乘法散列把 PC 均匀摊到 8192 槽，碰撞按 AFL 惯例
 *     容忍（少量边混叠不影响反馈方向）。
 */

#include "dtfuzz.h"
#include <string.h>

static uint16_t g_runStamp[DTFUZZ_MAP_SIZE]; /* per-exec edge stamps */
static uint8_t  g_virgin[DTFUZZ_MAP_SIZE];   /* cumulative seen edges */
static uint16_t g_generation;                /* 0 reserved = never stamped */
static uint32_t g_totalEdges;

/* GCC trace-pc 插桩回调：caller PC = 被插桩基本块地址 */
void __sanitizer_cov_trace_pc(void)
{
    uint32_t pc = (uint32_t)(uintptr_t)__builtin_return_address(0);
    uint32_t idx = (pc * 2654435761u) >> (32 - DTFUZZ_MAP_BITS);
    g_runStamp[idx] = g_generation;
}

void DtfuzzCovBeginExec(void)
{
    g_generation++;
    if (g_generation == 0) { /* u16 回绕：物理清空，世代从 1 重启 */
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
