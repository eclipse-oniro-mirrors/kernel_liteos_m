/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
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
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* 用例简要描述: 调试输出三接口：UartPuts 双锁态正向输出、LOS_PrintStr 超 128 字节非终止缓冲钳位返回 128、ABI 回传探针复核存活 */

#include "osTest.h"
#include "syscalls.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

static const CHAR g_misc008MsgLock[] = "ItLosBoxUsrMisc008: UartPuts isLock=TRUE\n";
static const CHAR g_misc008MsgNoLock[] = "ItLosBoxUsrMisc008: UartPuts isLock=FALSE\n";

static UINT32 TestCase(VOID)
{
    /* 200-byte non-terminated buffer, all 'A': the scan must stop at 128 */
    CHAR longBuf[200];
    UINT32 ret;
    UINT32 i;

    for (i = 0; i < sizeof(longBuf); i++) {
        longBuf[i] = 'A';
    }

    /* UartPuts 双锁态(VOID 返回无值可查, 存活探针是判据) */
    UartPuts(g_misc008MsgLock, sizeof(g_misc008MsgLock) - 1U, TRUE);
    UartPuts(g_misc008MsgNoLock, sizeof(g_misc008MsgNoLock) - 1U, FALSE);

    /* the 128-byte clamp: exactly 128 chars scanned and returned */
    ret = LOS_PrintStr(longBuf);
    ICUNIT_ASSERT_EQUAL(ret, 128U, ret);

    /* ABI alive probe: the gate still answers the magic value */
    ret = LOS_OffsetTest(1, 2, 3, 4, 5, 6, 7, 8);
    ICUNIT_ASSERT_EQUAL(ret, 0x12345678U, ret);

    return LOS_OK;
}

VOID ItLosBoxUsrMisc008(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrMisc008", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
