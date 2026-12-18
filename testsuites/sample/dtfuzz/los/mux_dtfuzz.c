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
 * los/mux_dtfuzz.c -- LOS 互斥锁族 3 目标（1:1 移植 sample/fuzz/los/mux）。
 * 旧用例的 helper 任务竞争段属多任务交互，归后续批次；本批覆盖
 * create/pend/post/delete 参数与顺序面。超时 0/1（新锁未持有时立即成功）。
 */

#include "dtfuzz.h"
#include "osTest.h"
#include "los_mux.h"

/* ---- mux_create ---- */
static int MuxCreateOneInput(const uint8_t *data, size_t size)
{
    (VOID)data; (VOID)size;
    UINT32 h = 0;
    if (LOS_MuxCreate(&h) == LOS_OK) { (VOID)LOS_MuxDelete(h); }
    return 0;
}
static const UINT8 kMuxCreateSeed[] = { 0x00 };
static const DtfuzzTarget kMuxCreate = {
    "mux_create", MuxCreateOneInput, kMuxCreateSeed, sizeof(kMuxCreateSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosMuxCreate, "ItDtfuzzLosMuxCreate", kMuxCreate, TEST_LOS, TEST_FN_KERNEL_MUTEX)

/* ---- mux_pend: 非阻塞 pend + post + 重复 pend 次数变异 ---- */
static int MuxPendOneInput(const uint8_t *data, size_t size)
{
    if (size < 1) { return 0; }
    UINT32 h = 0;
    if (LOS_MuxCreate(&h) != LOS_OK) { return 0; }
    UINT32 rounds = 1 + (data[0] % 4);
    for (UINT32 i = 0; i < rounds; i++) {
        (VOID)LOS_MuxPend(h, 0); /* 递归锁：同任务重复 pend 成功 */
        (VOID)LOS_MuxPost(h);
    }
    (VOID)LOS_MuxDelete(h);
    return 0;
}
static const UINT8 kMuxPendSeed[] = { 0x01 };
static const DtfuzzTarget kMuxPend = {
    "mux_pend", MuxPendOneInput, kMuxPendSeed, sizeof(kMuxPendSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosMuxPend, "ItDtfuzzLosMuxPend", kMuxPend, TEST_LOS, TEST_FN_KERNEL_MUTEX)

/* ---- mux_post: pend(1) + post ---- */
static int MuxPostOneInput(const uint8_t *data, size_t size)
{
    (VOID)data; (VOID)size;
    UINT32 h = 0;
    if (LOS_MuxCreate(&h) != LOS_OK) { return 0; }
    (VOID)LOS_MuxPend(h, 1);
    (VOID)LOS_MuxPost(h);
    (VOID)LOS_MuxPost(h); /* 未持有再 post：错误分支 */
    (VOID)LOS_MuxDelete(h);
    return 0;
}
static const UINT8 kMuxPostSeed[] = { 0x00 };
static const DtfuzzTarget kMuxPost = {
    "mux_post", MuxPostOneInput, kMuxPostSeed, sizeof(kMuxPostSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosMuxPost, "ItDtfuzzLosMuxPost", kMuxPost, TEST_LOS, TEST_FN_KERNEL_MUTEX)

VOID ItSuiteDtfuzzLosMux(VOID)
{
    ItDtfuzzLosMuxCreate();
    ItDtfuzzLosMuxPend();
    ItDtfuzzLosMuxPost();
}
