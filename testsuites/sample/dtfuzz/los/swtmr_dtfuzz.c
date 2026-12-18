/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 * (full license text: see it_dtfuzz.c in this directory)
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
