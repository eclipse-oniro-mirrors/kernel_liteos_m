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

#include "It_los_shell.h"
#include "shcmd.h"

#ifdef LOSCFG_SHELL_DMESG

#define SHELL048_BUF_SIZE 2048
#define SHELL048_LOG_SIZE (SHELL048_BUF_SIZE - sizeof(DmesgInfo))
#define SHELL048_HEAD_POS 100
#define SHELL048_CTRL_LEN 1900
#define SHELL048_NEW_LEN 50
#define SHELL048_RECORD_FAIL (-2)

static CHAR g_dmesg048Buf[SHELL048_BUF_SIZE];
static CHAR g_dmesg048Data[SHELL048_LOG_SIZE];
static CHAR g_dmesg048Read[SHELL048_LOG_SIZE];

static INT32 TestShell048Record(UINT32 len)
{
    return OsLogMemcpyRecord(g_dmesg048Data, len);
}

static INT32 TestShell048DrainThenRecord(UINT32 secondLen, UINT32 readLen)
{
    (VOID)LOS_DmesgClear();
    (VOID)TestShell048Record(SHELL048_HEAD_POS);
    (VOID)LOS_DmesgRead(g_dmesg048Read, SHELL048_HEAD_POS);
    (VOID)TestShell048Record(secondLen);
    (VOID)LOS_DmesgRead(g_dmesg048Read, readLen);
    if (TestShell048Record(SHELL048_NEW_LEN) != LOS_OK) {
        return SHELL048_RECORD_FAIL;
    }
    return LOS_DmesgRead(g_dmesg048Read, SHELL048_NEW_LEN);
}

/* Summary: OsShellInit; expects OK, ctrlRet=SHELL048_NEW_LEN. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    INT32 ctrlRet;
    INT32 endRet;
    UINT32 resizeRet;
    INT32 recAfterResize;

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_DmesgMemSet(g_dmesg048Buf, sizeof(g_dmesg048Buf));
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ctrlRet = TestShell048DrainThenRecord(SHELL048_CTRL_LEN, SHELL048_CTRL_LEN);

    endRet = TestShell048DrainThenRecord(SHELL048_LOG_SIZE - SHELL048_HEAD_POS, SHELL048_LOG_SIZE);

    resizeRet = LOS_DmesgMemSet(NULL, KERNEL_LOG_BUF_SIZE);
    recAfterResize = TestShell048Record(SHELL048_NEW_LEN);

    (VOID)LOS_DmesgClear();
    (VOID)LOS_DmesgMemSet(NULL, KERNEL_LOG_BUF_SIZE);
    (VOID)LOS_DmesgClear();

    ICUNIT_ASSERT_EQUAL(ctrlRet, SHELL048_NEW_LEN, ctrlRet);
    ICUNIT_ASSERT_EQUAL(endRet, SHELL048_NEW_LEN, endRet);
    ICUNIT_ASSERT_EQUAL(resizeRet, LOS_OK, resizeRet);
    ICUNIT_ASSERT_EQUAL(recAfterResize, LOS_OK, recAfterResize);

    return LOS_OK;
}

VOID ItLosShell048(VOID)
{
    TEST_ADD_CASE("ItLosShell048", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL_DMESG */
