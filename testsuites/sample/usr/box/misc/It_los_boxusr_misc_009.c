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

/* 用例简要描述: IPC syscall 负参数扫描：event/sem/mux/queue 后端 NULL 句柄/越界指针/垃圾 sId 的参数检查错误分支 */

#include "osTest.h"
#include "syscalls.h"
#include "../It_los_boxA_usr.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

/* not a valid sId encoding: no box/type prefix the decoder can resolve */
#define M009_GARBAGE_SID 0x7ABCDEF1U

static UINT32 TestCase(VOID)
{
    UINT32 sId = 0;
    UINT32 ret;

    /* ---- event: NULL output pointer -> LOS_ERRNO_EVENT_PTR_NULL ---- */
    ret = LOS_EventCreate(NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_EVENT_PTR_NULL, ret);

    /* ---- event: output pointer outside every usr window ---- */
    ret = LOS_EventCreate((UINT32 *)0x10U);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    /* ---- event: garbage sId delete (GetCB/param branch) ---- */
    ret = LOS_EventDelete(M009_GARBAGE_SID);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    /* ---- event: live sId, garbage-sId write/clear (error branches) ---- */
    ret = LOS_EventCreate(&sId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_EventWriteWithSId(M009_GARBAGE_SID, 0x1U);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_EventClearWithSId(M009_GARBAGE_SID, 0x1U);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_EventDelete(sId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* ---- sem: NULL handle -> LOS_ERRNO_SEM_PTR_NULL ---- */
    ret = LOS_SemCreate(0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SEM_PTR_NULL, ret);

    /* ---- sem: handle outside every usr window ---- */
    ret = LOS_SemCreate(0, (UINT32 *)0x10U);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    /* ---- sem: garbage sId delete ---- */
    ret = LOS_SemDelete(M009_GARBAGE_SID);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    /* ---- mux: handle outside every usr window (NULL is mux_001's) ---- */
    ret = LOS_MuxCreate((UINT32 *)0x10U);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    /* ---- mux: garbage sId pend/post (fail before any blocking) ---- */
    ret = LOS_MuxPend(M009_GARBAGE_SID, 0);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_MuxPost(M009_GARBAGE_SID);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    /* ---- queue: len == 0 -> LOS_ERRNO_QUEUE_PARA_ISZERO ---- */
    ret = LOS_QueueCreate("usrQ009", 0, &sId, 0, sizeof(UINT32));
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_QUEUE_PARA_ISZERO, ret);

    /* ---- queue: NULL queue handle ---- */
    ret = LOS_QueueCreate("usrQ009", 4, NULL, 0, sizeof(UINT32));
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
}

VOID ItLosBoxUsrMisc009(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrMisc009", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
