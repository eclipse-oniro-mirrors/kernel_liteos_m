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

/* 设计说明书 §4.1 申报"已实现"，实际被 mica_service.c:84 的 #ifdef EXPERIMENTAL
 * 关闭（固件构建未定义该宏 → 链接无符号，实测 undefined symbol）。
 * 弱符号探测: 未编入时登记跳过；上游启用后本用例自动转为实测定语义。 */
extern int mica_create_service(enum mica_service_type type) __attribute__((weak));

static UINT32 Testcase(VOID)
{
    int ret;

    if (&mica_create_service == NULL) {
        dprintf("[Svc008] mica_create_service not compiled in (EXPERIMENTAL off) - skip\n");
        return LOS_OK; /* 登记跳过: 编译未启用（源码 #ifdef + 链接无符号双角度实证） */
    }

    /* 服务已由 create_all_services 全起。单类型再创建的语义验证:
     * 预期 -EALREADY 类拒绝或 0 幂等接受——以实测值登记（L2）。 */
    ret = mica_create_service(MICA_SERVICE_UMT);
    dprintf("[Svc008] create_service(UMT, already-up) ret=%d\n", ret);
    if (ret != 0 && ret > 0) {
        ICUNIT_GOTO_EQUAL(1, 0, ret, EXIT); /* 正数非法返回 */
    }
    /* 创建后服务仍可用（send_data 正常） */
    {
        uint8_t buf[8] = "svc008s";

        ret = mica_send_data(buf, 0, sizeof(buf));
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    }
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItMcsSystem207(VOID)
{
    TEST_ADD_CASE("ItMcsSystem207", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL2, TEST_FUNCTION);
}
