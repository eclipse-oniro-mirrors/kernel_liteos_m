/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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

#ifdef LOSCFG_SHELL_DMESG

#define SHELL_TEST_DMESG_A_SIZE 2048
#define SHELL_TEST_DMESG_B_SIZE 1024
#define SHELL_TEST_DMESG_X_LEN  64
#define SHELL_TEST_DMESG_Y_LEN  100

static CHAR g_dmesgBufA[SHELL_TEST_DMESG_A_SIZE];
static CHAR g_dmesgBufB[SHELL_TEST_DMESG_B_SIZE];
static CHAR g_dmesgRead[SHELL_TEST_DMESG_A_SIZE];
static CHAR g_dmesgFill[SHELL_TEST_DMESG_A_SIZE + 512];

/* Summary: OsDmesgLvGet/DmesgMemSet/DmesgClear/OsLogRecordStr; expects OK/i/LOS_NOK/..., readRet=(INT32)logAreaA. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 savedLevel;
    INT32 readRet;
    UINT32 logAreaA = sizeof(g_dmesgBufA) - sizeof(DmesgInfo);
    UINT32 logAreaB = sizeof(g_dmesgBufB) - sizeof(DmesgInfo);
    UINT32 i;
    UINT32 round;
    UINT32 ok;
    UINT32 badIdx;

    savedLevel = OsDmesgLvGet();

    ret = LOS_DmesgMemSet(g_dmesgBufA, sizeof(g_dmesgBufA));
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    LOS_DmesgClear();

    (VOID)memset(g_dmesgFill, 'A', logAreaA);
    (VOID)OsLogRecordStr(g_dmesgFill, logAreaA);
    (VOID)memset(g_dmesgFill, 'B', logAreaA + 256);
    (VOID)OsLogRecordStr(g_dmesgFill, logAreaA + 256);

    readRet = LOS_DmesgRead(g_dmesgRead, logAreaA);
    ICUNIT_GOTO_EQUAL(readRet, (INT32)logAreaA, readRet, EXIT);
    ok = 1;
    for (i = 0; i < logAreaA; i++) {
        if (g_dmesgRead[i] != 'B') {
            ok = 0;
            break;
        }
    }
    ICUNIT_GOTO_EQUAL(ok, 1, i, EXIT);

    LOS_DmesgClear();
    for (round = 0; round < 3; round++) {
        for (i = 0; i < logAreaA; i++) {
            g_dmesgFill[i] = (CHAR)('0' + ((i + round) % 10));
        }
        (VOID)OsLogRecordStr(g_dmesgFill, logAreaA);
    }
    readRet = LOS_DmesgRead(g_dmesgRead, logAreaA);
    ICUNIT_GOTO_EQUAL(readRet, (INT32)logAreaA, readRet, EXIT);
    badIdx = 0;
    for (i = 0; i < logAreaA; i++) {
        if (g_dmesgRead[i] != (CHAR)('0' + ((i + 2) % 10))) {
            badIdx = i + 1;
            break;
        }
    }
    ICUNIT_GOTO_EQUAL(badIdx, 0, badIdx, EXIT);

    for (i = 0; i <= 5; i++) {
        ret = LOS_DmesgLvSet(i);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        ret = OsDmesgLvGet();
        ICUNIT_GOTO_EQUAL(ret, i, ret, EXIT);
    }

    ret = LOS_DmesgLvSet(6);
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);
    ret = OsDmesgLvGet();
    ICUNIT_GOTO_EQUAL(ret, 5, ret, EXIT);

    (VOID)memset(g_dmesgFill, 'X', SHELL_TEST_DMESG_X_LEN);
    (VOID)OsLogRecordStr(g_dmesgFill, SHELL_TEST_DMESG_X_LEN);
    LOS_DmesgClear();
    (VOID)memset(g_dmesgBufB, 0, sizeof(g_dmesgBufB));
    ret = LOS_DmesgMemSet(g_dmesgBufB, sizeof(g_dmesgBufB));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    readRet = LOS_DmesgRead(g_dmesgRead, logAreaB);
    ICUNIT_GOTO_EQUAL(readRet, 0, readRet, EXIT);
    ok = 1;
    for (i = 0; i < logAreaB; i++) {
        if (g_dmesgBufB[sizeof(DmesgInfo) + i] != 0) {
            ok = 0;
            break;
        }
    }
    ICUNIT_GOTO_EQUAL(ok, 1, i, EXIT);

    (VOID)memset(g_dmesgFill, 'Y', SHELL_TEST_DMESG_Y_LEN);
    (VOID)OsLogRecordStr(g_dmesgFill, SHELL_TEST_DMESG_Y_LEN);
    readRet = LOS_DmesgRead(g_dmesgRead, SHELL_TEST_DMESG_Y_LEN);
    ICUNIT_GOTO_EQUAL(readRet, SHELL_TEST_DMESG_Y_LEN, readRet, EXIT);
    ok = 1;
    for (i = 0; i < SHELL_TEST_DMESG_Y_LEN; i++) {
        if (g_dmesgRead[i] != 'Y') {
            ok = 0;
            break;
        }
    }
    ICUNIT_GOTO_EQUAL(ok, 1, i, EXIT);

EXIT:
    LOS_DmesgClear();
    (VOID)LOS_DmesgLvSet(savedLevel);
    ret = LOS_DmesgMemSet(NULL, KERNEL_LOG_BUF_SIZE);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
}

VOID ItLosShell008(VOID)
{
    TEST_ADD_CASE("ItLosShell008", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL_DMESG */
