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
    uint32_t rounds = 1 + (Rng() % 6);
    for (uint32_t r = 0; r < rounds; r++) {
        uint32_t op = Rng() % 10;
        size_t pos = Rng() % len;
        switch (op) {
            case 0:
                buf[pos] ^= (uint8_t)(1u << (Rng() % 8));
                break;
            case 1:
                buf[pos] = g_interesting[Rng() % sizeof(g_interesting)];
                break;
            case 2:
                buf[pos] = (uint8_t)Rng();
                break;
            case 3: {
                int delta = (int)(Rng() % 35) - 17;
                buf[pos] = (uint8_t)((int)buf[pos] + delta);
                break;
            }
            case 4: {
                if (len >= 4) {
                    size_t p = Rng() % (len - 3);
                    uint32_t v = (uint32_t)buf[p] | ((uint32_t)buf[p + 1] << 8) |
                                 ((uint32_t)buf[p + 2] << 16) | ((uint32_t)buf[p + 3] << 24);
                    v += (Rng() % 35) - 17;
                    buf[p] = (uint8_t)v;
                    buf[p + 1] = (uint8_t)(v >> 8);
                    buf[p + 2] = (uint8_t)(v >> 16);
                    buf[p + 3] = (uint8_t)(v >> 24);
                }
                break;
            }
            case 5: {
                size_t n = 1 + (Rng() % (len / 4 + 1));
                if (n > len) { n = len; }
                if (pos + n > len) { pos = len - n; }
                (void)memmove(buf + pos, buf + pos + n, len - pos - n);
                len -= n;
                break;
            }
            case 6: {
                size_t n = 1 + (Rng() % 8);
                if (len + n <= DTFUZZ_MAX_LEN) {
                    if (pos > len) { pos = len; }
                    (void)memmove(buf + pos + n, buf + pos, len - pos);
                    for (size_t i = 0; i < n; i++) { buf[pos + i] = (uint8_t)Rng(); }
                    len += n;
                }
                break;
            }
            case 7: {
                size_t n = 1 + (Rng() % 8);
                if (pos + n > len) { n = len - pos; }
                for (size_t i = 0; i < n; i++) { buf[pos + i] = (uint8_t)Rng(); }
                break;
            }
            case 8: {
                if ((splice != NULL) && (spliceLen > 0)) {
                    size_t n = 1 + (Rng() % spliceLen);
                    if (n > len - pos) { n = len - pos; }
                    size_t sp = Rng() % spliceLen;
                    if (sp + n > spliceLen) { n = spliceLen - sp; }
                    (void)memcpy(buf + pos, splice + sp, n);
                }
                break;
            }
            case 9: {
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
        if (len == 0) {
            buf[0] = (uint8_t)Rng();
            len = 1;
        }
    }
    if (len > DTFUZZ_MAX_LEN) { len = DTFUZZ_MAX_LEN; }
    return len;
}
