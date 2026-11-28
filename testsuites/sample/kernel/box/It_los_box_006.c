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

#include "It_los_box.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

static UINT32 Testcase(VOID)
{
    CHAR *name = NULL;
    TSK_INFO_S taskInfo;
    UINT32 ret;

    name = LOS_CurTaskNameGet();
    ICUNIT_ASSERT_NOT_EQUAL(name == NULL, TRUE, 0);
    ICUNIT_ASSERT_NOT_EQUAL(name[0], '\0', 0);

    (VOID)memset_s(&taskInfo, sizeof(TSK_INFO_S), 0, sizeof(TSK_INFO_S));
    ret = LOS_TaskInfoGet(LOS_CurTaskIDGet(), &taskInfo);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(strcmp(name, taskInfo.acName), 0, 0);

    ICUNIT_ASSERT_EQUAL(strcmp(LOS_CurTaskNameGet(), name), 0, 0);

    return LOS_OK;
}

VOID ItLosBox006(VOID)
{
    TEST_ADD_CASE("ItLosBox006", Testcase, TEST_LOS, TEST_TASK, TEST_LEVEL1, TEST_FUNCTION);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif
