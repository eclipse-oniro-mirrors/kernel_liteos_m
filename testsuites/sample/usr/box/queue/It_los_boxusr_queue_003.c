/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 * 
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 * 
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 * 
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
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

#include "osTest.h"
#include "syscalls.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 queueID = 0;
    UINT32 msg = 0xC0FFEE00;
    QUEUE_INFO_S info;

    ret = LOS_QueueCreate("q003", 2, &queueID, 0, 8);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    (VOID)memset_s(&info, sizeof(QUEUE_INFO_S), 0, sizeof(QUEUE_INFO_S));
    ret = LOS_QueueInfoGet(queueID, &info);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(info.queueLen, 2, info.queueLen, EXIT);
    ICUNIT_GOTO_EQUAL(info.writableCnt, 2, info.writableCnt, EXIT);
    ICUNIT_GOTO_EQUAL(info.readableCnt, 0, info.readableCnt, EXIT);

    ret = LOS_QueueWriteCopy(queueID, &msg, sizeof(msg), 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    (VOID)memset_s(&info, sizeof(QUEUE_INFO_S), 0, sizeof(QUEUE_INFO_S));
    ret = LOS_QueueInfoGet(queueID, &info);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(info.queueLen, 2, info.queueLen, EXIT);
    ICUNIT_GOTO_EQUAL(info.writableCnt, 1, info.writableCnt, EXIT);
    ICUNIT_GOTO_EQUAL(info.readableCnt, 1, info.readableCnt, EXIT);

    ret = LOS_QueueInfoGet(0xFFFFFFF0, &info);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_QueueDelete(queueID);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
EXIT:
    (VOID)LOS_QueueDelete(queueID);
    return LOS_OK;
}

VOID ItLosBoxUsrQueue003(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrQueue003", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
