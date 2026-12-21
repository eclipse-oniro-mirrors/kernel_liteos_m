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
#include "los_sec_pri.h"
#include "los_mux_pri.h"
#if (LOSCFG_TEST_BOX_USR_EXT == 1) && defined(LOSCFG_BASE_IPC_MUX)

#define EXT_MUX008_BAD_PRO  3U

/* 用例简要描述: OsMuxSetAttr accepts the three documented properties and rejects the rest */

static UINT32 Mux008Case(VOID)
{
    UINT32 mux = 0;
    UINT32 ret;

    ret = OsMuxSetAttr(0U, (UINT32)OS_MUX_PROP_MUX_PRIO, 1U);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SEC_INVALID_SID, ret);

    ret = OsMuxCreate(&mux, 0U);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = OsMuxSetAttr(mux, EXT_MUX008_BAD_PRO, 1U);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_MUX_INVAL_ATTR, ret, EXIT);

    ret = OsMuxSetAttr(mux, (UINT32)OS_MUX_PROP_MUX_PRIO, (UINT32)LOS_TASK_PRIORITY_LOWEST);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = OsMuxSetAttr(mux, (UINT32)OS_MUX_PROP_MUX_PRIO, (UINT32)LOS_TASK_PRIORITY_LOWEST + 1U);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_MUX_INVAL_ATTR, ret, EXIT);

    ret = OsMuxSetAttr(mux, (UINT32)OS_MUX_PROP_MUX_TYPE, (UINT32)MUX_TYPE_VAL_MAX - 1U);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = OsMuxSetAttr(mux, (UINT32)OS_MUX_PROP_MUX_TYPE, (UINT32)MUX_TYPE_VAL_MAX);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_MUX_INVAL_ATTR, ret, EXIT);

    ret = OsMuxSetAttr(mux, (UINT32)OS_MUX_PROP_MUX_PROTOCOL, (UINT32)MUX_PROT_VAL_MAX - 1U);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = OsMuxSetAttr(mux, (UINT32)OS_MUX_PROP_MUX_PROTOCOL, (UINT32)MUX_PROT_VAL_MAX);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_MUX_INVAL_ATTR, ret, EXIT);

    ret = LOS_MuxDelete(mux);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    return LOS_OK;
EXIT:
    (VOID)LOS_MuxDelete(mux);
    return LOS_NOK;
}

VOID ItLosBoxUsrMux008(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrMux008", Mux008Case, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
