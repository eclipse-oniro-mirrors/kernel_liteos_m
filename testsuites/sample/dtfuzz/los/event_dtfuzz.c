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
