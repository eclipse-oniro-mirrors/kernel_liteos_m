/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and in binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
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

const char *tbl_lookup(int idx)
{
    static const char *const names[] = {
        /* 0: */ "alpha",   /* 1: */ "bravo",  /* 2: */ "charlie", /* 3: */ "delta",
        /* 4: */ "echo",    /* 5: */ "foxtrot", /* 6: */ "golf",   /* 7: */ "hotel",
        /* 8: */ "india",   /* 9: */ "juliet", /* 10: */ "kilo",   /* 11: */ "lima",
        /* 12: */ "mike",   /* 13: */ "november", /* 14: */ "oscar", /* 15: */ "papa",
    };
    if ((idx < 0) || (idx > 15)) { /* 15:valid range */
        return "?";
    }
    return names[idx];
}

/* .rodata: numeric table consumed by .text (cycle over all rows) */
static const int squares[8] = {1, 4, 9, 16, 25, 36, 49, 64}; /* 8:rows */

int table_sum(int round)
{
    int acc = 0;
    int i;
    for (i = 0; i < 8; i++) { /* 8:rows */
        acc += squares[i] % (round + 1); /* 1:avoid div-by-zero */
    }
    return acc;
}

/* .data: writable state, read/written across calls (GOT-relative access) */
int complex_state = 100;
static int busy_count;          /* .bss: zero-init */
static char tag_buf[32];        /* 32:bytes, .bss */

int state_advance(int delta)
{
    busy_count++;
    complex_state += delta;
    tag_buf[busy_count % 32] = (char)('A' + (busy_count % 26)); /* 32:buf 26:letters */
    return complex_state;
}

int state_busy(void)
{
    return busy_count;
}

/* .text: cross-section knot - rodata table drives writes into .data */
int complex_mix(int x, int y)
{
    int t = table_sum(x & 0x7); /* 0x7:mask to table range */
    int s = state_advance(y);
    return t + s + (tbl_lookup(x & 0xF)[0]); /* 0xF:clamp index, first char */
}
