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

/* 用例简要描述: 杂项 syscall 负参与生命周期：swtmr 垃圾 sId 四操作与完整生命周期、EventPoll/CondVar/QueueInfo 垃圾参、QueueCreate 长名截断 */

#include "osTest.h"
#include "syscalls.h"
#include "../It_los_boxA_usr.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

/* not a valid sId encoding: no box/type prefix the decoder can resolve */
#define M010_GARBAGE_SID 0x7ABCDEF1U

static VOID M010SwtHandler(UINT32 arg)
{
    (VOID)arg;
}

static UINT32 TestCase(VOID)
{
    UINT32 swtmrId = 0;
    UINT32 tick = 0;
    UINT32 condSid = 0;
    UINT32 muxId = 0;
    UINT32 queueID = 0;
    UINT32 readSize = 0;
    UINT32 msg = 0x1234U;
    UINT32 ret;

    /* ---- swtmr: garbage sId (decode error branches) ---- */
    ret = LOS_SwtmrStart(M010_GARBAGE_SID);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_SwtmrStop(M010_GARBAGE_SID);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_SwtmrDelete(M010_GARBAGE_SID);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_SwtmrTimeGet(M010_GARBAGE_SID, &tick);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    /* ---- swtmr: full valid lifecycle ---- */
    ret = LOS_SwtmrCreate(100, LOS_SWTMR_MODE_ONCE, M010SwtHandler, &swtmrId, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* created but not started: the TimeGet NOT_STARTED branch */
    ret = LOS_SwtmrTimeGet(swtmrId, &tick);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SWTMR_NOT_STARTED, ret);

    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_SwtmrStop(swtmrId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* deleted id: post-delete start probe (freed-slot branch) */
    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    /* ---- event: garbage-sId poll (decode error branch, never blocks) ---- */
    ret = LOS_EventPollWithSId(M010_GARBAGE_SID, 0x1U, LOS_WAITMODE_OR);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    /* ---- condvar: garbage sId signal/delete ---- */
    ret = OsCondVarSignal(M010_GARBAGE_SID, FALSE);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);
    ret = OsCondVarDelete(M010_GARBAGE_SID);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    /* ---- condvar: wait with a garbage argument on either side ---- */
    ret = LOS_MuxCreate(&muxId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = OsCondVarCreate(&condSid);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = OsCondVarWait(condSid, M010_GARBAGE_SID, 0);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);
    ret = OsCondVarWait(M010_GARBAGE_SID, muxId, 0);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    (VOID)OsCondVarDelete(condSid);
    (VOID)LOS_MuxDelete(muxId);

    /* ---- queue: over-long name (OsBoxQueueNameCopy branches) ---- */
    ret = LOS_QueueCreate("m010-long-queue-name-aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
                          4, &queueID, 0, sizeof(UINT32));
    if (ret == LOS_OK) {
        /* NULL-buffer write/read on a live queue (param-check branches) */
        ret = LOS_QueueWriteCopy(queueID, NULL, sizeof(UINT32), LOS_NO_WAIT);
        ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);
        ret = LOS_QueueReadCopy(queueID, NULL, &readSize, LOS_NO_WAIT);
        ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);
        /* zero-size write (param branch) */
        ret = LOS_QueueWriteCopy(queueID, &msg, 0, LOS_NO_WAIT);
        ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

        (VOID)LOS_QueueDelete(queueID);
        queueID = 0;
    }

    /* ---- queue: garbage-sId info get (decode error branch) ---- */
    {
        QUEUE_INFO_S info;
        ret = LOS_QueueInfoGet(M010_GARBAGE_SID, &info);
        ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);
    }

    return LOS_OK;
}

VOID ItLosBoxUsrMisc010(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrMisc010", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
