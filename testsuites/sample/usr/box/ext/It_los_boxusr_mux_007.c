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

#include "It_los_boxA_usr_ext_util.h"
#if (LOSCFG_TEST_BOX_USR_EXT == 1) && defined(LOSCFG_BASE_IPC_MUX)

#define EXT_MUX007_MAX 64U

static const UINT32 g_extMux007RoSlot = 0U;

/* 用例简要描述: OsMuxCreate checks the sId pointer and reports pool exhaustion */

static UINT32 Mux007Case(VOID)
{
    UINT32 muxIds[EXT_MUX007_MAX] = {0};
    UINT32 mux = 0;
    UINT32 count = 0;
    UINT32 idx;
    UINT32 ret;

    ret = OsMuxCreate(NULL, 0U);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_MUX_PTR_NULL, ret);
    ret = OsMuxCreate((UINT32 *)(UINTPTR)&g_extMux007RoSlot, 0U);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_MUX_PTR_NULL, ret);

    ret = OsMuxCreate(&mux, 0U);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_MuxPend(mux, 0U);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT1);
    ret = LOS_MuxHeld(mux);
    ICUNIT_GOTO_EQUAL(ret, 1U, ret, EXIT1);
    ret = LOS_MuxPost(mux);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT1);
    ret = LOS_MuxDelete(mux);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_OK;
    for (count = 0; count < EXT_MUX007_MAX; count++) {
        ret = OsMuxCreate(&muxIds[count], 0U);
        if (ret != LOS_OK) {
            break;
        }
    }
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_MUX_ALL_BUSY, ret, EXIT);
    ICUNIT_GOTO_EQUAL(count == 0U, FALSE, count, EXIT);
    ICUNIT_GOTO_EQUAL(count < EXT_MUX007_MAX, TRUE, count, EXIT);

    ret = OsMuxCreate(&mux, 0U);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_MUX_ALL_BUSY, ret, EXIT);
    for (idx = 0; idx < count; idx++) {
        ret = LOS_MuxDelete(muxIds[idx]);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    }
    count = 0;
    ret = OsMuxCreate(&mux, 0U);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_MuxDelete(mux);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    return LOS_OK;
EXIT1:
    (VOID)LOS_MuxDelete(mux);
    return LOS_NOK;
EXIT:
    for (idx = 0; idx < count; idx++) {
        (VOID)LOS_MuxDelete(muxIds[idx]);
    }
    return LOS_NOK;
}

VOID ItLosBoxUsrMux007(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrMux007", Mux007Case, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
