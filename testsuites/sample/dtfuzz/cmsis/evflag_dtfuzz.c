/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 * (full license text: see it_dtfuzz.c in this directory)
 */

/* cmsis/evflag_dtfuzz.c -- CMSIS 事件标志 1 目标（移植 oseventflagsnew_set_wait_clear_get_delete）。
 * flags 字节驱动；先 set 后 wait 同 flags → 立即返回不睡眠。 */

#include "dtfuzz.h"
#include "osTest.h"
#include "cmsis_os2.h"

static int CmsisEvflagOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    osEventFlagsId_t eid = osEventFlagsNew(NULL);
    if (eid == NULL) { return 0; }
    UINT32 flags = DtfuzzRdU32(data, size, 0);
    (VOID)osEventFlagsSet(eid, flags);
    (VOID)osEventFlagsWait(eid, flags, osFlagsWaitAny, 1);
    (VOID)osEventFlagsClear(eid, flags);
    (VOID)osEventFlagsGet(eid);
    (VOID)osEventFlagsGetName(eid);
    (VOID)osEventFlagsDelete(eid);
    return 0;
}
static const UINT8 kCmsisEvflagSeed[] = { 0x01, 0, 0, 0 };
static const DtfuzzTarget kCmsisEvflag = {
    "cmsis_evflag", CmsisEvflagOneInput, kCmsisEvflagSeed, sizeof(kCmsisEvflagSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzCmsisEvflag, "ItDtfuzzCmsisEvflag", kCmsisEvflag, TEST_COMPAT, TEST_FN_COMPAT_CMSIS)

VOID ItSuiteDtfuzzCmsisEvflag(VOID)
{
    ItDtfuzzCmsisEvflag();
}
