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
#include "boxes_conf.h"
#if (LOSCFG_TEST_BOX_USR_EXT == 1)

static const UINT32 g_extSwtmr003RoSlot = 0U;

/* 用例简要描述: OsSwtmrUsrTaskInit refuses a second init and OsSwtmrHandlerItemGet refuses bad output pointers */

static UINT32 Swtmr003Case(VOID)
{
    SwtmrHandlerItem item;
    UINT32 ret;

    ret = OsSwtmrUsrTaskInit((UINT16)LOS_BOXA_ID, BOX_EXT_TASK_STACK_SIZE);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SWTMR_INIT, ret);
    ret = OsSwtmrUsrTaskInit((UINT16)LOSCFG_BASE_BOX_MAX_LIMIT, BOX_EXT_TASK_STACK_SIZE);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SWTMR_TASK_CREATE_FAILED, ret);

    ret = OsSwtmrHandlerItemGet(NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);
    ret = OsSwtmrHandlerItemGet((SwtmrHandlerItem *)(UINTPTR)&g_extSwtmr003RoSlot);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);
    ret = OsSwtmrHandlerItemGet(&item);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);
    return LOS_OK;
}

VOID ItLosBoxUsrSwtmr003(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrSwtmr003", Swtmr003Case, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
