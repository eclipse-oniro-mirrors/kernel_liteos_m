/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor that of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "osTest.h"
#include "It_los_event.h"

/* 用例简要描述: LOS_EventPoll/LOS_EventClear 负参分支:NULL 指针/零事件掩码/非法模式 分别返回对应错误码 */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 eventId = 0;

    /* F-Inv: LOS_EventPoll NULL 指针 -> LOS_ERRNO_EVENT_PTR_NULL (los_event.c:211) */
    ret = LOS_EventPoll(NULL, 0x1, LOS_WAITMODE_OR);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_EVENT_PTR_NULL, ret);

    /* F-Inv: LOS_EventPoll 零事件掩码 -> LOS_ERRNO_EVENT_EVENTMASK_INVALID */
    ret = LOS_EventPoll(&eventId, 0, LOS_WAITMODE_OR);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_EVENT_EVENTMASK_INVALID, ret);

    /* F-Inv: LOS_EventPoll 非法模式(OR/AND 同时置位) -> LOS_ERRNO_EVENT_FLAGS_INVALID */
    ret = LOS_EventPoll(&eventId, 0x1, LOS_WAITMODE_OR | LOS_WAITMODE_AND);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_EVENT_FLAGS_INVALID, ret);

    /* F-Inv: LOS_EventClear NULL 控制块 -> LOS_ERRNO_EVENT_PTR_NULL (los_event.c:274) */
    ret = LOS_EventClear(NULL, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_EVENT_PTR_NULL, ret);

    /* F-Pos: 上述拒绝调用均未改动传入的 eventId */
    ICUNIT_ASSERT_EQUAL(eventId, 0, eventId);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_EVENT
 * @par TestCase_Number
 * ItLosEvent050
 * @par TestCase_TestCase_Type
 * Function test
 * @brief LOS_EventPoll / LOS_EventClear reject invalid arguments with their specific error codes.
 * @par TestCase_Pretreatment_Condition
 * task context, event module enabled.
 * @par TestCase_Test_Steps
 * step1: LOS_EventPoll(NULL, ..), LOS_EventPoll(.., 0, ..), LOS_EventPoll(.., OR|AND).
 * step2: LOS_EventClear(NULL, 0).
 * @par TestCase_Expected_Result
 * 1.PTR_NULL / EVENTMASK_INVALID / FLAGS_INVALID / PTR_NULL are returned and no state is changed.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

VOID ItLosEvent050(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosEvent050", Testcase, TEST_LOS, TEST_FN_KERNEL_EVENT, TEST_LEVEL0, TEST_FUNCTION);
}
