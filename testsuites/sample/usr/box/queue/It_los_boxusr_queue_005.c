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
#define USR_ERR_QUEUE_INVALID_ADDR   LOS_ERRNO_OS_ERROR(LOS_MOD_QUE, 0x30)

static UINT32 TestCase(VOID)
{
    UINT32 ret;
    UINT32 sId = 0;
    UINT32 preSid;
    UINT32 rdSize;
    UINT32 msgOut[USR_SQ_MSGSIZE / sizeof(UINT32)] = {0x55667788, 0x99AABBCC};
    UINT32 msgIn[USR_SQ_MSGSIZE / sizeof(UINT32)] = {0};
    static UINT32 queueMem[USR_SQ_MEMLEN];

    ret = LOS_QueueCreateStatic("sq005", USR_SQ_LEN, NULL, 0, USR_SQ_MSGSIZE, queueMem, sizeof(queueMem));
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_QUEUE_CREAT_PTR_NULL, ret, EXIT);

    ret = LOS_QueueCreateStatic("sq005", 0, &sId, 0, USR_SQ_MSGSIZE, queueMem, sizeof(queueMem));
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_QUEUE_PARA_ISZERO, ret, EXIT);
    ret = LOS_QueueCreateStatic("sq005", USR_SQ_LEN, &sId, 0, 0, queueMem, sizeof(queueMem));
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_QUEUE_PARA_ISZERO, ret, EXIT);
    ret = LOS_QueueCreateStatic("sq005", 0, &sId, 0, OS_NULL_SHORT, queueMem, sizeof(queueMem));
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_QUEUE_SIZE_TOO_BIG, ret, EXIT);
    ret = LOS_QueueCreateStatic("sq005", USR_SQ_LEN, &sId, 0, USR_SQ_MSGSIZE, queueMem, sizeof(queueMem) - 1);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_QUEUE_CREATE_NO_MEMORY, ret, EXIT);
    ICUNIT_GOTO_EQUAL(sId, 0, sId, EXIT);

    ret = LOS_QueueCreateStatic("sq005", USR_SQ_LEN, &sId, 0, USR_SQ_MSGSIZE, NULL, sizeof(queueMem));
    ICUNIT_GOTO_EQUAL(ret, USR_ERR_QUEUE_INVALID_ADDR, ret, EXIT);
    ICUNIT_GOTO_EQUAL(sId, 0, sId, EXIT);

    ret = LOS_QueueCreateStatic("sq005", USR_SQ_LEN, &sId, 0, USR_SQ_MSGSIZE, queueMem, sizeof(queueMem));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_QueueDelete(sId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    preSid = sId;
    sId = preSid;
    ret = LOS_QueueCreateStatic("sq005", USR_SQ_LEN, &sId, 0, USR_SQ_MSGSIZE, queueMem, sizeof(queueMem));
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
    return LOS_OK;
}

#else

static UINT32 TestCase(VOID)
{
    return LOS_OK;
}

#endif

VOID ItLosBoxUsrQueue005(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrQueue005", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
