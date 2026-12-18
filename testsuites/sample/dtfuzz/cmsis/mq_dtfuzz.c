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
