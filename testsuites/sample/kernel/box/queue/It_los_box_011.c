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
#include "los_queue_pri.h"
#include "los_sec_pri.h"

#if (LOSCFG_QUEUE_STATIC_ALLOCATION == 1)

#define BOX_SQ_LEN       3
#define BOX_SQ_MSGSIZE   8
#define BOX_SQ_NODE      (BOX_SQ_MSGSIZE + sizeof(UINT32))
#define BOX_SQ_MEMLEN    ((BOX_SQ_LEN * BOX_SQ_NODE) / sizeof(UINT32))

static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 sId = 0;
    UINT32 loop;
    UINT32 readSize;
    UINT32 msgOut[BOX_SQ_MSGSIZE / sizeof(UINT32)] = {0x11112222, 0x33334444};
    UINT32 msgIn[BOX_SQ_MSGSIZE / sizeof(UINT32)] = {0};
    static UINT32 queueMem[BOX_SQ_MEMLEN];
    static UINT8 infoBuf[QUEUE_ALL_INFO_SIZE(LOSCFG_BASE_CORE_TSK_LIMIT)];
    QUEUE_HEAD_INFO_S *info = (QUEUE_HEAD_INFO_S *)infoBuf;

    ret = LOS_QueueCreateStatic("SQ11", BOX_SQ_LEN, &sId, 0, BOX_SQ_MSGSIZE, queueMem, sizeof(queueMem));
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_NOT_EQUAL(sId, 0, sId);
    ICUNIT_ASSERT_EQUAL(OS_SID_BID_IS_KER(sId), 1, sId);

    ret = LOS_QueueInfoAllGet(sId, LOSCFG_BASE_CORE_TSK_LIMIT, info, sizeof(infoBuf));
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL((info->uwQueueID < LOSCFG_BASE_IPC_QUEUE_LIMIT), 1, info->uwQueueID);

    ret = LOS_QueueWriteCopy(sId, msgOut, sizeof(msgOut), 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(queueMem[0], msgOut[0], queueMem[0]);
    ICUNIT_ASSERT_EQUAL(queueMem[1], msgOut[1], queueMem[1]);

    readSize = sizeof(msgIn);
    ret = LOS_QueueReadCopy(sId, msgIn, &readSize, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(msgIn[0], msgOut[0], msgIn[0]);
    ICUNIT_ASSERT_EQUAL(msgIn[1], msgOut[1], msgIn[1]);

    ret = LOS_QueueDelete(sId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_QueueWriteCopy(sId, msgOut, sizeof(msgOut), 0);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    for (loop = 0; loop < (LOSCFG_BASE_IPC_QUEUE_LIMIT + 2); loop++) {
        sId = 0;
        ret = LOS_QueueCreateStatic("SQ11", BOX_SQ_LEN, &sId, 0, BOX_SQ_MSGSIZE, queueMem, sizeof(queueMem));
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
        ret = LOS_QueueDelete(sId);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    }
    return LOS_OK;
}

#else

static UINT32 TestCase(VOID)
{
    return LOS_OK;
}

#endif

VOID ItLosBox011(VOID)
{
    TEST_ADD_CASE("ItLosBox011", TestCase, TEST_LOS, TEST_TASK, TEST_LEVEL1, TEST_FUNCTION);
}
