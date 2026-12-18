/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 * (full license text: see it_dtfuzz.c in this directory)
 */

/*
 * los/event_dtfuzz.c -- LOS 事件族 2 目标（1:1 移植 sample/fuzz/los/event）。
 * eventMask/mode 字节驱动；read 超时 1 tick（不匹配时短睡眠，预算降档）。
 */

#include "dtfuzz.h"
#include "osTest.h"
#include "los_event.h"

/* ---- event_read: mask/mode 变异 ---- */
static int EventReadOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    EVENT_CB_S ev;
    if (LOS_EventInit(&ev) != LOS_OK) { return 0; }
    (VOID)LOS_EventWrite(&ev, 0x1);
    (VOID)LOS_EventRead(&ev, DtfuzzRdU32(data, size, 0),
                        DtfuzzRdU32(data, size, 4) & 1, 1);
    (VOID)LOS_EventDestroy(&ev);
    return 0;
}
static const UINT8 kEventReadSeed[] = { 0x01, 0, 0, 0, 0x00, 0, 0, 0 };
static const DtfuzzTarget kEventRead = {
    "event_read", EventReadOneInput, kEventReadSeed, sizeof(kEventReadSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosEventRead, "ItDtfuzzLosEventRead", kEventRead, TEST_LOS, TEST_FN_KERNEL_EVENT)

/* ---- event_write: mask 变异 ---- */
static int EventWriteOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    EVENT_CB_S ev;
    if (LOS_EventInit(&ev) != LOS_OK) { return 0; }
    (VOID)LOS_EventWrite(&ev, DtfuzzRdU32(data, size, 0));
    (VOID)LOS_EventDestroy(&ev);
    return 0;
}
static const UINT8 kEventWriteSeed[] = { 0x01, 0, 0, 0 };
static const DtfuzzTarget kEventWrite = {
    "event_write", EventWriteOneInput, kEventWriteSeed, sizeof(kEventWriteSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosEventWrite, "ItDtfuzzLosEventWrite", kEventWrite, TEST_LOS, TEST_FN_KERNEL_EVENT)

VOID ItSuiteDtfuzzLosEvent(VOID)
{
    ItDtfuzzLosEventRead();
    ItDtfuzzLosEventWrite();
}
