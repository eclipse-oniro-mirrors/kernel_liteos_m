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
 * los/sem_dtfuzz.c -- LOS 信号量族 5 目标（1:1 移植 sample/fuzz/los/sem）。
 * 字节驱动参数取代 DT_SetGet 抽样；句柄类变异经 FuzzGuard 重定向保护。
 * 每目标入口即主机 DTFuzz 形态的 LLVMFuzzerTestOneInput。
 */

#include "dtfuzz.h"
#include "osTest.h"
#include "fuzz_common.h"
#include "los_sem.h"

/* ---- sem_create: LOS_SemCreate(count 变异) ---- */
static int SemCreateOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 h = 0;
    if (LOS_SemCreate((UINT16)(DtfuzzRdU32(data, size, 0) & 0xFFFF), &h) == LOS_OK) {
        (VOID)LOS_SemDelete(h);
    }
    return 0;
}
static const UINT8 kSemCreateSeed[] = { 0x01, 0x00, 0x00, 0x00 };
static const DtfuzzTarget kSemCreate = {
    "sem_create", SemCreateOneInput, kSemCreateSeed, sizeof(kSemCreateSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosSemCreate, "ItDtfuzzLosSemCreate", kSemCreate, TEST_LOS, TEST_FN_KERNEL_SEM)

/* ---- sem_delete: 变异句柄经守卫，自建句柄无条件兜底删 ---- */
static int SemDeleteOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 h = 0;
    if (LOS_SemCreate(1, &h) != LOS_OK) { return 0; }
    UINT32 mId = FuzzGuardSemId(DtfuzzRdU32(data, size, 0), h);
    (VOID)LOS_SemDelete(mId);
    (VOID)LOS_SemDelete(h); /* 同 exec 兜底（mId 可能已删 h） */
    return 0;
}
static const UINT8 kSemDeleteSeed[] = { 0x00, 0x00, 0x00, 0x00 };
static const DtfuzzTarget kSemDelete = {
    "sem_delete", SemDeleteOneInput, kSemDeleteSeed, sizeof(kSemDeleteSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosSemDelete, "ItDtfuzzLosSemDelete", kSemDelete, TEST_LOS, TEST_FN_KERNEL_SEM)

/* ---- sem_getvalue: count 变异 + GetValue 契约（创建后计数必须==count） ---- */
static int SemGetValueOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 h = 0;
    UINT16 count = (UINT16)(DtfuzzRdU32(data, size, 0) & 0xFFFF);
    if (LOS_SemCreate(count, &h) != LOS_OK) { return 0; }
    INT32 val = -1;
    UINT32 ret = LOS_SemGetValue(h, &val);
    (VOID)LOS_SemDelete(h);
    if ((ret == LOS_OK) && (val != (INT32)count)) {
        return 1; /* 契约违约：新建信号量计数 != 创建值 */
    }
    return 0;
}
static const UINT8 kSemGetValueSeed[] = { 0x01, 0x00, 0x00, 0x00 };
static const DtfuzzTarget kSemGetValue = {
    "sem_getvalue", SemGetValueOneInput, kSemGetValueSeed, sizeof(kSemGetValueSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosSemGetValue, "ItDtfuzzLosSemGetValue", kSemGetValue, TEST_LOS, TEST_FN_KERNEL_SEM)

/* ---- sem_pend: 非阻塞 pend + 1/8 概率阻塞段(1 tick) + 超限错误分支 ---- */
static int SemPendOneInput(const uint8_t *data, size_t size)
{
    if (size < 5) { return 0; }
    UINT32 h = 0;
    if (LOS_SemCreate(1, &h) == LOS_OK) {
        (VOID)LOS_SemPend(h, 0);
        (VOID)LOS_SemDelete(h);
    }
    if ((data[4] & 0x7) == 0) { /* 阻塞路径低频采样，防睡眠主导 */
        UINT32 s2 = 0;
        if (LOS_SemCreate(0, &s2) == LOS_OK) {
            (VOID)LOS_SemPend(s2, 1);
            (VOID)LOS_SemPost(s2);
            (VOID)LOS_SemDelete(s2);
        }
    }
    (VOID)LOS_SemPend(LOSCFG_BASE_IPC_SEM_LIMIT + 1, 0); /* 超限错误分支 */
    return 0;
}
static const UINT8 kSemPendSeed[] = { 0x01, 0x00, 0x00, 0x00, 0x00 };
static const DtfuzzTarget kSemPend = {
    "sem_pend", SemPendOneInput, kSemPendSeed, sizeof(kSemPendSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosSemPend, "ItDtfuzzLosSemPend", kSemPend, TEST_LOS, TEST_FN_KERNEL_SEM)

/* ---- sem_post: post 计数契约（每次成功 post 计数必须 +1） ---- */
static int SemPostOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 h = 0;
    if (LOS_SemCreate(1, &h) != LOS_OK) { return 0; }
    UINT32 posts = 1 + (data[0] % 4);
    INT32 expect = 1;
    for (UINT32 i = 0; i < posts; i++) {
        if (LOS_SemPost(h) == LOS_OK) { expect++; }
    }
    INT32 val = -1;
    UINT32 ret = LOS_SemGetValue(h, &val);
    (VOID)LOS_SemDelete(h);
    if ((ret == LOS_OK) && (val != expect)) {
        return 2; /* 契约违约：post 成功但计数未按次递增 */
    }
    return 0;
}
static const UINT8 kSemPostSeed[] = { 0x01, 0x00, 0x00, 0x00 };
static const DtfuzzTarget kSemPost = {
    "sem_post", SemPostOneInput, kSemPostSeed, sizeof(kSemPostSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosSemPost, "ItDtfuzzLosSemPost", kSemPost, TEST_LOS, TEST_FN_KERNEL_SEM)

VOID ItSuiteDtfuzzLosSem(VOID)
{
    ItDtfuzzLosSemCreate();
    ItDtfuzzLosSemDelete();
    ItDtfuzzLosSemGetValue();
    ItDtfuzzLosSemPend();
    ItDtfuzzLosSemPost();
}
