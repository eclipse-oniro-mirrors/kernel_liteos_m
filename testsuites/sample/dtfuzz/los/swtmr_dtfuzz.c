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
 * los/swtmr_dtfuzz.c -- LOS 软件定时器 2 目标（1:1 移植 sample/fuzz/los/swtmr）。
 * interval/mode 字节驱动；创建即删（不 start）或 start→timeget→delete。
 */

#include "dtfuzz.h"
#include "osTest.h"
#include "los_swtmr.h"

static VOID FzSwtmrCb(UINTPTR arg) { (VOID)arg; }

/* ---- swtmr_create: interval/mode 变异 ---- */
static int SwtmrCreateOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    UINT32 tid = 0;
    UINT32 interval = DtfuzzRdU32(data, size, 0) % 8 + 1;
    UINT8 mode = (UINT8)(DtfuzzRdU32(data, size, 4) & 1);
    if (LOS_SWTMR_CREATE(interval, mode, (SWTMR_PROC_FUNC)FzSwtmrCb, &tid, 0) == LOS_OK) {
        (VOID)LOS_SwtmrDelete(tid);
    }
    return 0;
}
static const UINT8 kSwtmrCreateSeed[] = { 0x03, 0, 0, 0, 0x00, 0, 0, 0 };
static const DtfuzzTarget kSwtmrCreate = {
    "swtmr_create", SwtmrCreateOneInput, kSwtmrCreateSeed, sizeof(kSwtmrCreateSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosSwtmrCreate, "ItDtfuzzLosSwtmrCreate", kSwtmrCreate, TEST_LOS, TEST_FN_KERNEL_SWTMR)

/* ---- swtmr_timeget: start → timeget → delete ---- */
static int SwtmrTimeGetOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 tid = 0;
    UINT32 interval = DtfuzzRdU32(data, size, 0) % 8 + 1;
    if (LOS_SWTMR_CREATE(interval, 0, (SWTMR_PROC_FUNC)FzSwtmrCb, &tid, 0) != LOS_OK) { return 0; }
    (VOID)LOS_SwtmrStart(tid);
    UINT32 tick = 0;
    (VOID)LOS_SwtmrTimeGet(tid, &tick);
    (VOID)LOS_SwtmrDelete(tid);
    return 0;
}
static const UINT8 kSwtmrTimeGetSeed[] = { 0x03, 0, 0, 0 };
static const DtfuzzTarget kSwtmrTimeGet = {
    "swtmr_timeget", SwtmrTimeGetOneInput, kSwtmrTimeGetSeed, sizeof(kSwtmrTimeGetSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosSwtmrTimeGet, "ItDtfuzzLosSwtmrTimeGet", kSwtmrTimeGet, TEST_LOS, TEST_FN_KERNEL_SWTMR)

VOID ItSuiteDtfuzzLosSwtmr(VOID)
{
    ItDtfuzzLosSwtmrCreate();
    ItDtfuzzLosSwtmrTimeGet();
}
