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
 * dtfuzz_mut.c -- AFL 式 havoc 字节变异器。
 *
 * 与仓库旧"模拟 fuzz"(DT_SetGet* 参数级偏置变异)的本质区别：
 *   变异对象是 README 标准化的 (data, size) 字节流本身，长度/内容/操作
 *   序列全部由字节驱动，配合覆盖反馈保留"开辟新边"的输入——即真正的
 *   coverage-guided fuzzing，而非固定分布的参数抽样。
 *
 * PRNG: xorshift32，每目标固定种子（可复现）；不依赖 libc rand。
 * 所有操作保证 buf 访问不越界，长度钳制在 [1, DTFUZZ_MAX_LEN]。
 */

#include "dtfuzz.h"
#include <string.h>

static uint32_t g_rng = 0x12345678u;

static uint32_t Rng(void)
{
    uint32_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng = x;
    return x;
}

void DtfuzzMutSeed(uint32_t seed)
{
    g_rng = (seed != 0) ? seed : 1u;
}

/* AFL 有趣值表：边界/符号位/2^n 附近，专打比较分支 */
static const uint8_t g_interesting[] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x07, 0x08, 0x0F,
    0x10, 0x1F, 0x20, 0x3F, 0x40, 0x7F, 0x80, 0x81,
    0xFE, 0xFF,
};

size_t DtfuzzHavoc(uint8_t *buf, size_t len, const uint8_t *splice, size_t spliceLen)
{
    if ((buf == NULL) || (len == 0)) {
        return 0;
    }
    uint32_t rounds = 1 + (Rng() % 6); /* 1..6 轮叠加变异 */
    for (uint32_t r = 0; r < rounds; r++) {
        uint32_t op = Rng() % 10;
        size_t pos = Rng() % len;
        switch (op) {
            case 0: /* 位翻转 */
                buf[pos] ^= (uint8_t)(1u << (Rng() % 8));
                break;
            case 1: /* 有趣值替换 */
                buf[pos] = g_interesting[Rng() % sizeof(g_interesting)];
                break;
            case 2: /* 随机字节替换 */
                buf[pos] = (uint8_t)Rng();
                break;
            case 3: { /* 字节算术 ±17 */
                int delta = (int)(Rng() % 35) - 17;
                buf[pos] = (uint8_t)((int)buf[pos] + delta);
                break;
            }
            case 4: { /* 16/32 位小端算术（打尺寸/计数参数） */
                if (len >= 4) {
                    size_t p = Rng() % (len - 3);
                    uint32_t v = (uint32_t)buf[p] | ((uint32_t)buf[p + 1] << 8) | /* 8: 第 1 字节移位 */
                                 ((uint32_t)buf[p + 2] << 16) | ((uint32_t)buf[p + 3] << 24); /* 16/24: 第 2/3 字节移位 */
                    v += (Rng() % 35) - 17;
                    buf[p] = (uint8_t)v;
                    buf[p + 1] = (uint8_t)(v >> 8);
                    buf[p + 2] = (uint8_t)(v >> 16);
                    buf[p + 3] = (uint8_t)(v >> 24);
                }
                break;
            }
            case 5: { /* 删除块 */
                size_t n = 1 + (Rng() % (len / 4 + 1));
                if (n > len) { n = len; }
                if (pos + n > len) { pos = len - n; }
                (void)memmove(buf + pos, buf + pos + n, len - pos - n);
                len -= n;
                break;
            }
            case 6: { /* 插入随机块 */
                size_t n = 1 + (Rng() % 8);
                if (len + n <= DTFUZZ_MAX_LEN) {
                    if (pos > len) { pos = len; }
                    (void)memmove(buf + pos + n, buf + pos, len - pos);
                    for (size_t i = 0; i < n; i++) { buf[pos + i] = (uint8_t)Rng(); }
                    len += n;
                }
                break;
            }
            case 7: { /* 随机块覆写 */
                size_t n = 1 + (Rng() % 8);
                if (pos + n > len) { n = len - pos; }
                for (size_t i = 0; i < n; i++) { buf[pos + i] = (uint8_t)Rng(); }
                break;
            }
            case 8: { /* 语料拼接（跨输入基因重组） */
                if ((splice != NULL) && (spliceLen > 0)) {
                    size_t n = 1 + (Rng() % spliceLen);
                    if (n > len - pos) { n = len - pos; }
                    size_t sp = Rng() % spliceLen;
                    if (sp + n > spliceLen) { n = spliceLen - sp; }
                    (void)memcpy(buf + pos, splice + sp, n);
                }
                break;
            }
            case 9: { /* 截断或随机延伸 */
                if ((Rng() & 1) && (len > 1)) {
                    len = 1 + (Rng() % len);
                } else if (len < DTFUZZ_MAX_LEN) {
                    size_t n = 1 + (Rng() % 8);
                    if (len + n > DTFUZZ_MAX_LEN) { n = DTFUZZ_MAX_LEN - len; }
                    for (size_t i = 0; i < n; i++) { buf[len + i] = (uint8_t)Rng(); }
                    len += n;
                }
                break;
            }
            default:
                break;
        }
        if (len == 0) { /* 删除操作可能清空：保底 1 字节 */
            buf[0] = (uint8_t)Rng();
            len = 1;
        }
    }
    if (len > DTFUZZ_MAX_LEN) { len = DTFUZZ_MAX_LEN; }
    return len;
}
