/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 * (full license text: see it_dtfuzz.c in this directory)
 */

/* cmsis/mq_dtfuzz.c -- CMSIS 消息队列 1 目标（移植 osmessagequeuenew_put_get_getcount_delete）。
 * 深度/节点尺寸字节驱动；put/get 超时 1（新队列非满/非空立即成功）。 */

#include "dtfuzz.h"
#include "osTest.h"
#include "cmsis_os2.h"
#include <string.h>

static int CmsisMqOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    UINT32 depth = DtfuzzRdU32(data, size, 0) % 32 + 1;
    UINT32 msgSize = DtfuzzRdU32(data, size, 4) % 64 + 1;
    osMessageQueueId_t mid = osMessageQueueNew(depth, msgSize, NULL);
    if (mid == NULL) { return 0; }
    UINT8 msg[64];
    (VOID)memset(msg, 0, sizeof(msg));
    (VOID)osMessageQueuePut(mid, msg, 0, 1);
    (VOID)osMessageQueueGet(mid, msg, NULL, 1);
    (VOID)osMessageQueueGetCount(mid);
    (VOID)osMessageQueueGetName(mid);
    (VOID)osMessageQueueGetCapacity(mid);
    (VOID)osMessageQueueGetMsgSize(mid);
    (VOID)osMessageQueueGetSpace(mid);
    (VOID)osMessageQueueDelete(mid);
    return 0;
}
static const UINT8 kCmsisMqSeed[] = { 0x04, 0, 0, 0, 0x08, 0, 0, 0 };
static const DtfuzzTarget kCmsisMq = {
    "cmsis_mq", CmsisMqOneInput, kCmsisMqSeed, sizeof(kCmsisMqSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzCmsisMq, "ItDtfuzzCmsisMq", kCmsisMq, TEST_COMPAT, TEST_FN_COMPAT_CMSIS)

VOID ItSuiteDtfuzzCmsisMq(VOID)
{
    ItDtfuzzCmsisMq();
}
