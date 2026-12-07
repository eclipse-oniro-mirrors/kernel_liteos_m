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

#if (LOSCFG_QUEUE_STATIC_ALLOCATION == 1)

#define USR_SQ_LEN       2
#define USR_SQ_MSGSIZE   8
#define USR_SQ_NODE      (USR_SQ_MSGSIZE + sizeof(UINT32))
#define USR_SQ_MEMLEN    ((USR_SQ_LEN * USR_SQ_NODE) / sizeof(UINT32))

static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 sId = 0;
    UINT32 dynId = 0;
    UINT32 stale;
    UINT32 rdSize;
    UINT32 msgOut[USR_SQ_MSGSIZE / sizeof(UINT32)] = {0x11112222, 0x33334444};
    UINT32 msgIn[USR_SQ_MSGSIZE / sizeof(UINT32)] = {0};
    static UINT32 queueMem[USR_SQ_MEMLEN];
    QUEUE_INFO_S info;

    ret = LOS_QueueCreateStatic("sq002", USR_SQ_LEN, &sId, 0, USR_SQ_MSGSIZE, queueMem, sizeof(queueMem));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(sId, 0, sId, EXIT);

    ret = LOS_QueueWriteCopy(sId, msgOut, sizeof(msgOut), LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(queueMem[0], msgOut[0], queueMem[0], EXIT);
    ICUNIT_GOTO_EQUAL(queueMem[1], msgOut[1], queueMem[1], EXIT);

    rdSize = sizeof(msgIn);
    ret = LOS_QueueReadCopy(sId, msgIn, &rdSize, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(rdSize, sizeof(msgIn), rdSize, EXIT);
    ICUNIT_GOTO_EQUAL(msgIn[0], msgOut[0], msgIn[0], EXIT);
    ICUNIT_GOTO_EQUAL(msgIn[1], msgOut[1], msgIn[1], EXIT);

    (VOID)memset_s(&info, sizeof(QUEUE_INFO_S), 0, sizeof(QUEUE_INFO_S));
    ret = LOS_QueueInfoGet(sId, &info);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(info.queueLen, USR_SQ_LEN, info.queueLen, EXIT);
    ICUNIT_GOTO_EQUAL(info.queueSize, USR_SQ_NODE, info.queueSize, EXIT);
    ICUNIT_GOTO_EQUAL(info.writableCnt, USR_SQ_LEN, info.writableCnt, EXIT);
    ICUNIT_GOTO_EQUAL(info.readableCnt, 0, info.readableCnt, EXIT);

    ret = LOS_QueueCreate("sq002d", USR_SQ_LEN, &dynId, 0, USR_SQ_MSGSIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_QUEUE_CB_UNAVAILABLE, ret, EXIT);
    dynId = 0;

    stale = sId;
    ret = LOS_QueueDelete(sId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    sId = 0;

    ret = LOS_QueueCreate("sq002d", USR_SQ_LEN, &dynId, 0, USR_SQ_MSGSIZE);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueCreateStatic("sq002", USR_SQ_LEN, &sId, 0, USR_SQ_MSGSIZE, queueMem, sizeof(queueMem));
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_QUEUE_CB_UNAVAILABLE, ret, EXIT);
    sId = 0;
    ret = LOS_QueueDelete(dynId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    dynId = 0;

    ret = LOS_QueueWriteCopy(stale, msgOut, sizeof(msgOut), LOS_NO_WAIT);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(stale);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_QueueCreateStatic("sq002", USR_SQ_LEN, &sId, 0, USR_SQ_MSGSIZE, queueMem, sizeof(queueMem));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueWriteCopy(sId, msgOut, sizeof(msgOut), LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    rdSize = sizeof(msgIn);
    ret = LOS_QueueReadCopy(sId, msgIn, &rdSize, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_EQUAL(msgIn[0], msgOut[0], msgIn[0], EXIT);
    ret = LOS_QueueDelete(sId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    sId = 0;

    return LOS_OK;
EXIT:
    if (sId != 0) {
        (VOID)LOS_QueueDelete(sId);
    }
    if (dynId != 0) {
        (VOID)LOS_QueueDelete(dynId);
    }
    return LOS_OK;
}

#else

static UINT32 TestCase(VOID)
{
    return LOS_OK;
}

#endif

VOID ItLosBoxUsrQueue002(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrQueue002", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
