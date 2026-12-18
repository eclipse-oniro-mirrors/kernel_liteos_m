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

/*
 * STATIC payload exercising address materialization: .data slots holding
 * .text function addresses and .rodata/.bss object addresses (GOT-heavy, the
 * shape -msingle-pic-base / -mno-pic-data-is-text-relative change); built in
 * two flavors by gen_static_ld.py.
 */

int node_base = 10;              /* .data */
static int node_acc;             /* .bss */
static const int weights[4] = {2, 3, 5, 7}; /* 4:entries, .rodata */

static int weight_pick(int i)
{
    return weights[i & 0x3]; /* 0x3:index mask */
}

static int plain_step(int v)
{
    return v * 2 + 1; /* 2:scale */
}

/* .data: function pointer table (text addresses in a writable section) */
static int (*const steps[2])(int) = {plain_step, weight_pick}; /* 2:entries */

int node_step(int x)
{
    node_acc += steps[x & 0x1](x); /* 0x1:selector */
    return node_base + node_acc;
}

/* .rodata: pointer to the .data global (rodata holding a data address) */
static int *const tracker = &node_acc;

int node_track(void)
{
    return *tracker;
}

/* .bss: back-pointer array filled at call time (code address -> data slot) */
static int (*volatile fn_slot)(void);

int node_bind(void)
{
    fn_slot = node_track; /* .text address written into .bss */
    return (fn_slot == node_track) ? 1 : 0;
}

/* recursion via address-of-self keeps a text address live in registers */
int node_fib(int n)
{
    if (n < 2) { /* 2:fib base */
        return n;
    }
    return node_fib(n - 1) + node_fib(n - 2); /* 1:2:step */
}

int node_mix(int a, int b)
{
    return node_step(a) + node_fib(b & 0x5) + node_track(); /* 0x5:clamp */
}
