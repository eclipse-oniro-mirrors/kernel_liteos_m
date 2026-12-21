/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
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

static volatile UINT32 g_extQueue006State = 0;
static volatile UINT32 g_extQueue006ReadRet = 0;
static UINT32 g_extQueue006Id = 0;

/* 用例简要描述: 有读者阻塞的队列删除返回 IN_TSKUSE，释放读者后删除成功 */

static UINT32 ExtQueue006Child(UINTPTR arg)
{
    UINT32 msg = 0;
    UINT32 msgSize = sizeof(msg);

    (VOID)arg;

    g_extQueue006State = 1U;
    g_extQueue006ReadRet = LOS_QueueReadCopy(g_extQueue006Id, &msg,
                                             &msgSize, LOS_WAIT_FOREVER);
    g_extQueue006State = 2U;
    return 0U;
}

static UINT32 Queue006Case(VOID)
{
    UINT32 child = 0;
    UINT32 msg = 0xA5U;
    UINT32 ret;

    g_extQueue006State = 0U;
    g_extQueue006ReadRet = 0U;
    ret = LOS_QueueCreate("extQ006", 4, &g_extQueue006Id, 0, sizeof(UINT32));
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = BoxExtSpawn(ExtQueue006Child, "extq006c", &child);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_TaskDelay(BOX_EXT_REAP_TICKS);
    if (g_extQueue006State != 1U) {
        ICUNIT_GOTO_EQUAL(g_extQueue006ReadRet, LOS_OK, g_extQueue006ReadRet, EXIT);
    }
    ICUNIT_GOTO_EQUAL(g_extQueue006State, 1U, g_extQueue006State, EXIT);

    ret = LOS_QueueDelete(g_extQueue006Id);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_QUEUE_IN_TSKUSE, ret, EXIT);

    ret = LOS_QueueWriteCopy(g_extQueue006Id, &msg, sizeof(msg), 0U);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    (VOID)BoxExtWaitState(&g_extQueue006State, 2U);
    ICUNIT_GOTO_EQUAL(g_extQueue006State, 2U, g_extQueue006State, EXIT);
    ICUNIT_GOTO_EQUAL(g_extQueue006ReadRet, LOS_OK, g_extQueue006ReadRet, EXIT);
    BoxExtReap();

    ret = LOS_QueueDelete(g_extQueue006Id);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    return LOS_OK;
EXIT:
    (VOID)LOS_QueueDelete(g_extQueue006Id);
    return LOS_OK;
}

VOID ItLosBoxUsrQueue006(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrQueue006", Queue006Case, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
