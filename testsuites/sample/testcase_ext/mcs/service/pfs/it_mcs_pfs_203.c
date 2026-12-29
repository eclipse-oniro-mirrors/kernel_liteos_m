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

/* 用例简要描述: ItMcsPfs203 pfs_getcwd/pfs_chdir 工作目录往返与绝对路径恢复 */
static UINT32 Testcase(VOID)
{
    char base[256];
    char now[256];
    int ret;

    (void)memset(base, 0, sizeof(base));
    (void)memset(now, 0, sizeof(now));

    /* 记住初始 cwd。实现契约：成功返回 cwd 字符串长度（>=0）而非 0 */
    ret = pfs_getcwd(base, sizeof(base));
    ICUNIT_GOTO_EQUAL(ret >= 0, 1, ret, EXIT);
    ret = pfs_chdir("/mnt");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pfs_getcwd(now, sizeof(now));
    ICUNIT_GOTO_EQUAL(ret >= 0, 1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(strcmp(now, "/mnt"), 0, 1, EXIT);

    /* 用记录的绝对路径恢复原 cwd 并复核 */
    ret = pfs_chdir(base);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pfs_getcwd(now, sizeof(now));
    ICUNIT_GOTO_EQUAL(ret >= 0, 1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(strcmp(now, base), 0, 1, EXIT);

    /* path=NULL：从核侧 -EINVAL */
    ret = pfs_chdir(NULL);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
    return LOS_OK;
EXIT:
    if (base[0] != '\0') {
        (void)pfs_chdir(base); /* best-effort 恢复，避免残留影响后续用例 */
    }
    return LOS_NOK;
}

VOID ItMcsPfs203(VOID)
{
    TEST_ADD_CASE("ItMcsPfs203", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_NPPROXY, TEST_LEVEL1, TEST_FUNCTION);
}
