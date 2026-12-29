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

static void ApiUmtCb(const void *data, int data_len, void *priv)
{
    (void)data; (void)data_len; (void)priv;
}

static UINT32 Testcase(VOID)
{
    uint8_t buf[16];
    size_t len = sizeof(buf);
    int ret;

    /* cb=NULL */
    ret = mica_umt_register_rcv_cb(NULL, NULL);
    ICUNIT_GOTO_EQUAL(ret, -22, ret, EXIT);

    /* 正常注册 */
    ret = mica_umt_register_rcv_cb(ApiUmtCb, NULL);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* 重复注册 → -EALREADY */
    ret = mica_umt_register_rcv_cb(ApiUmtCb, NULL);
    ICUNIT_GOTO_EQUAL(ret, -114, ret, EXIT);

    /* 回调模式中调 mica_rcv_data → -EBUSY（§4.2.4 互斥） */
    ret = mica_rcv_data(buf, &len);
    dprintf("[ApiUmt01] rcv in cb-mode ret=%d\n", ret);
    ICUNIT_GOTO_EQUAL(ret, -16, ret, EXIT);

    /* 注销后 rcv_data 不再 -EBUSY（未就绪/阻塞语义恢复） */
    ret = mica_umt_unregister_rcv_cb();
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsUmt001(VOID)
{
    TEST_ADD_CASE("ItMcsUmt001", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICASVC, TEST_LEVEL1, TEST_FUNCTION);
}
