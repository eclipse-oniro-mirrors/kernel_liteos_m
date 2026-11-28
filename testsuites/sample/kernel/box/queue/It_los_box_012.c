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

#define BOX_SQ_LEN       2
#define BOX_SQ_MSGSIZE   8
#define BOX_SQ_NODE      (BOX_SQ_MSGSIZE + sizeof(UINT32))
#define BOX_SQ_MEMLEN    ((BOX_SQ_LEN * BOX_SQ_NODE) / sizeof(UINT32))

static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 sId = 0;
    UINT32 queSid;
    UINT32 semSid;
    UINT32 msgOut[BOX_SQ_MSGSIZE / sizeof(UINT32)] = {0x55667788, 0x99AABBCC};
    static UINT32 queueMem[BOX_SQ_MEMLEN];

    ret = LOS_QueueCreateStatic("SQ12", BOX_SQ_LEN, NULL, 0, BOX_SQ_MSGSIZE, queueMem, sizeof(queueMem));
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_QUEUE_CREAT_PTR_NULL, ret);
    ret = LOS_QueueCreateStatic("SQ12", BOX_SQ_LEN, &sId, 0, BOX_SQ_MSGSIZE, NULL, sizeof(queueMem));
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_QUEUE_INVALID_ADDR, ret);
    ret = LOS_QueueCreateStatic("SQ12", 0, &sId, 0, BOX_SQ_MSGSIZE, queueMem, sizeof(queueMem));
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_QUEUE_PARA_ISZERO, ret);
    ret = LOS_QueueCreateStatic("SQ12", 0, &sId, 0, OS_NULL_SHORT, queueMem, sizeof(queueMem));
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_QUEUE_SIZE_TOO_BIG, ret);
    ret = LOS_QueueCreateStatic("SQ12", BOX_SQ_LEN, &sId, 0, BOX_SQ_MSGSIZE, queueMem, sizeof(queueMem) - 1);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_QUEUE_CREATE_NO_MEMORY, ret);
    ICUNIT_ASSERT_EQUAL(sId, 0, sId);

    queSid = LOS_GenSId((UINT32)LOS_SID_TYPE_QUE);
    ICUNIT_ASSERT_NOT_EQUAL(queSid, 0, queSid);
    sId = queSid;
    ret = LOS_QueueCreateStatic("SQ12", BOX_SQ_LEN, &sId, 0, BOX_SQ_MSGSIZE, queueMem, sizeof(queueMem));
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(sId, queSid, sId);
    ret = LOS_QueueDelete(sId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    semSid = LOS_GenSId((UINT32)LOS_SID_TYPE_SEM);
    ICUNIT_ASSERT_NOT_EQUAL(semSid, 0, semSid);
    sId = semSid;
    ret = LOS_QueueCreateStatic("SQ12", BOX_SQ_LEN, &sId, 0, BOX_SQ_MSGSIZE, queueMem, sizeof(queueMem));
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_NOT_EQUAL(sId, semSid, sId);
    ret = LOS_QueueWriteCopy(sId, msgOut, sizeof(msgOut), 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_QueueDelete(sId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_SIdDelete(semSid);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    queSid = LOS_GenSId((UINT32)LOS_SID_TYPE_QUE);
    ICUNIT_ASSERT_NOT_EQUAL(queSid, 0, queSid);
    ret = LOS_SIdDelete(queSid);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    sId = queSid;
    ret = LOS_QueueCreateStatic("SQ12", BOX_SQ_LEN, &sId, 0, BOX_SQ_MSGSIZE, queueMem, sizeof(queueMem));
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_QueueWriteCopy(sId, msgOut, sizeof(msgOut), 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_QueueDelete(sId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    return LOS_OK;
}

#else

static UINT32 TestCase(VOID)
{
    return LOS_OK;
}

#endif

VOID ItLosBox012(VOID)
{
    TEST_ADD_CASE("ItLosBox012", TestCase, TEST_LOS, TEST_TASK, TEST_LEVEL1, TEST_FUNCTION);
}
