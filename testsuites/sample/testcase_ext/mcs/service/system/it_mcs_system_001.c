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
#include "it_mcs.h"

static UINT32 Testcase(VOID)
{
    int ret;

    /* type 越界族: -1 / MAX / 超范围（实测记录行为，不崩溃为底线） */
    ret = mica_service_is_ready((enum mica_service_type)-1);
    dprintf("[ApiSvc01] type=-1 ret=%d\n", ret);

    ret = mica_service_is_ready(MICA_SERVICE_MAX);
    dprintf("[ApiSvc01] type=MAX ret=%d\n", ret);

    ret = mica_service_is_ready((enum mica_service_type)99);
    dprintf("[ApiSvc01] type=99 ret=%d\n", ret);

    /* 对照: 合法三类型均为 0/1 二值 */
    ret = mica_service_is_ready(MICA_SERVICE_RPC);
    ICUNIT_GOTO_EQUAL((ret == 0 || ret == 1), 1, ret, EXIT);
    ret = mica_service_is_ready(MICA_SERVICE_TTY);
    ICUNIT_GOTO_EQUAL((ret == 0 || ret == 1), 1, ret, EXIT);
    ret = mica_service_is_ready(MICA_SERVICE_UMT);
    ICUNIT_GOTO_EQUAL((ret == 0 || ret == 1), 1, ret, EXIT);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsSystem001(VOID)
{
    TEST_ADD_CASE("ItMcsSystem001", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL2, TEST_FUNCTION);
}
