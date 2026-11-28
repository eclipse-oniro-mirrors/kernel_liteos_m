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

#include "It_los_event.h"
#include "los_event_sid.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

#define EVENT_TEST_MASK 0xF

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 sid = 0;

    ret = LOS_EventCreate(&sid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_EventPollWithSId(sid, 0, LOS_WAITMODE_OR);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_EVENT_EVENTMASK_INVALID, ret, EXIT);
    ret = LOS_EventPollWithSId(sid, 0x1, LOS_WAITMODE_OR | LOS_WAITMODE_AND);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_EVENT_FLAGS_INVALID, ret, EXIT);
    ret = LOS_EventPollWithSId(sid, 0x1, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_EVENT_FLAGS_INVALID, ret, EXIT);

    ret = LOS_EventPollWithSId(sid, EVENT_TEST_MASK, LOS_WAITMODE_OR);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = LOS_EventPollWithSId(sid, EVENT_TEST_MASK, LOS_WAITMODE_AND);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = LOS_EventWriteWithSId(sid, 0x3);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_EventPollWithSId(sid, 0x6, LOS_WAITMODE_OR);
    ICUNIT_GOTO_EQUAL(ret, 0x2, ret, EXIT);

    ret = LOS_EventPollWithSId(sid, EVENT_TEST_MASK, LOS_WAITMODE_OR);
    ICUNIT_GOTO_EQUAL(ret, 0x3, ret, EXIT);

    ret = LOS_EventPollWithSId(sid, 0x1, LOS_WAITMODE_OR | LOS_WAITMODE_CLR);
    ICUNIT_GOTO_EQUAL(ret, 0x1, ret, EXIT);

    ret = LOS_EventPollWithSId(sid, EVENT_TEST_MASK, LOS_WAITMODE_OR);
    ICUNIT_GOTO_EQUAL(ret, 0x2, ret, EXIT);

    ret = LOS_EventClearWithSId(sid, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventWriteWithSId(sid, 0x6);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_EventPollWithSId(sid, 0x6, LOS_WAITMODE_AND);
    ICUNIT_GOTO_EQUAL(ret, 0x6, ret, EXIT);

    ret = LOS_EventPollWithSId(sid, 0x7, LOS_WAITMODE_AND);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = LOS_EventPollWithSId(sid, 0x6, LOS_WAITMODE_AND | LOS_WAITMODE_CLR);
    ICUNIT_GOTO_EQUAL(ret, 0x6, ret, EXIT);

    ret = LOS_EventPollWithSId(sid, EVENT_TEST_MASK, LOS_WAITMODE_OR);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = LOS_EventDelete(sid);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_EventPollWithSId(sid, 0x1, LOS_WAITMODE_OR);
    ICUNIT_ASSERT_NOT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
EXIT:
    (VOID)LOS_EventDelete(sid);
    return LOS_OK;
}

VOID ItLosEvent053(VOID)
{
    TEST_ADD_CASE("ItLosEvent053", Testcase, TEST_LOS, TEST_EVENT, TEST_LEVEL1, TEST_FUNCTION);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif
