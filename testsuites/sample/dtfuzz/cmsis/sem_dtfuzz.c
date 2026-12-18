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

/* cmsis/sem_dtfuzz.c -- CMSIS 信号量 1 目标（移植 ossemaphorenew_acquire_release_delete）。
 * count/max 字节驱动；只操作自建 id（野 id/双删探针留旧套件隔离）。 */

#include "dtfuzz.h"
#include "osTest.h"
#include "cmsis_os2.h"

static int CmsisSemOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    UINT32 count = DtfuzzRdU32(data, size, 0) % 32 + 1;
    UINT32 max = DtfuzzRdU32(data, size, 4) % 4;
    osSemaphoreId_t sid = osSemaphoreNew(count, max, NULL);
    if (sid == NULL) { return 0; }
    (VOID)osSemaphoreAcquire(sid, 1);
    (VOID)osSemaphoreRelease(sid);
    (VOID)osSemaphoreGetCount(sid);
    (VOID)osSemaphoreGetName(sid);
    (VOID)osSemaphoreDelete(sid);
    return 0;
}
static const UINT8 kCmsisSemSeed[] = { 0x04, 0, 0, 0, 0x01, 0, 0, 0 };
static const DtfuzzTarget kCmsisSem = {
    "cmsis_sem", CmsisSemOneInput, kCmsisSemSeed, sizeof(kCmsisSemSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzCmsisSem, "ItDtfuzzCmsisSem", kCmsisSem, TEST_COMPAT, TEST_FN_COMPAT_CMSIS)

VOID ItSuiteDtfuzzCmsisSem(VOID)
{
    ItDtfuzzCmsisSem();
}
