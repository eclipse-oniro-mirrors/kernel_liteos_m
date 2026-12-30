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

#define SHELL041_BUF_SIZE 2048
#define SHELL041_LOG_SIZE (SHELL041_BUF_SIZE - sizeof(DmesgInfo))
#define SHELL041_DATA_LEN 8192
#define SHELL041_READ_LEN 100
#define SHELL041_READ_SMALL 50
#define SHELL041_CROSS_LEN 2040
#define SHELL041_TINY_SIZE 4
#define SHELL041_HUGE_SIZE "100000000"
#define SHELL041_EDGE_LEN (SHELL041_LOG_SIZE - SHELL041_READ_SMALL)

static CHAR g_dmesg041Buf[SHELL041_BUF_SIZE];
static CHAR g_dmesg041Data[SHELL041_DATA_LEN];
static CHAR g_dmesg041Read[SHELL041_READ_LEN];
static CHAR g_dmesg041ReadAll[SHELL041_LOG_SIZE];

static INT32 TestShell041Record(UINT32 len)
{
    return OsLogMemcpyRecord(g_dmesg041Data, len);
}

static INT32 TestShell041RecordWith(CHAR mark, UINT32 len)
{
    (VOID)memset_s(g_dmesg041Data, sizeof(g_dmesg041Data), mark, len);
    return OsLogMemcpyRecord(g_dmesg041Data, len);
}

static BOOL TestShell041AllIs(const CHAR *buf, UINT32 len, CHAR mark)
{
    UINT32 loop;

    for (loop = 0; loop < len; loop++) {
        if (buf[loop] != mark) {
            return FALSE;
        }
    }
    return TRUE;
}

static UINT32 TestShell041WriteUpToEnd(VOID)
{
    INT32 recRet;
    INT32 readRet;
    INT32 readAllRet;

    (VOID)LOS_DmesgClear();
    recRet = TestShell041RecordWith('A', SHELL041_READ_SMALL);
    readRet = LOS_DmesgRead(g_dmesg041Read, SHELL041_READ_SMALL);
    if ((recRet != LOS_OK) || (readRet != SHELL041_READ_SMALL)) {
        return 1;
    }
    if (TestShell041RecordWith('B', SHELL041_LOG_SIZE) != LOS_OK) {
        return 2;
    }
    if (TestShell041RecordWith('C', SHELL041_EDGE_LEN) != LOS_OK) {
        return 3;
    }
    if (TestShell041RecordWith('D', SHELL041_READ_SMALL) != LOS_OK) {
        return 4;
    }
    readAllRet = LOS_DmesgRead(g_dmesg041ReadAll, sizeof(g_dmesg041ReadAll));
    if (readAllRet != (INT32)SHELL041_LOG_SIZE) {
        return 5;
    }
    if (!TestShell041AllIs(g_dmesg041ReadAll, SHELL041_EDGE_LEN, 'C') ||
        !TestShell041AllIs(g_dmesg041ReadAll + SHELL041_EDGE_LEN, SHELL041_READ_SMALL, 'D')) {
        return 6;
    }
    return LOS_OK;
}

/* Summary: OsShellInit/OsShellCmdDmesg; expects OK, setRet=LOS_OK. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 setRet;
    UINT32 edgeRet;
    UINT32 restoreRet;
    INT32 crossRecRet;
    INT32 crossReadRet;
    INT32 crossOverRet;
    INT32 longRet1;
    INT32 longRet2;
    INT32 fullRet;
    INT32 readRet1;
    INT32 readRecRet;
    INT32 readRet2;
    INT32 overRecRet;
    INT32 memRet;
    INT32 sizeRet;
    const CHAR *argvSize[3] = {"dmesg", "-s", SHELL041_HUGE_SIZE};

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    (VOID)memset_s(g_dmesg041Data, sizeof(g_dmesg041Data), 'A', sizeof(g_dmesg041Data));

    setRet = LOS_DmesgMemSet(g_dmesg041Buf, sizeof(g_dmesg041Buf));
    (VOID)LOS_DmesgClear();

    crossRecRet = TestShell041Record(100);
    crossReadRet = LOS_DmesgRead(g_dmesg041Read, SHELL041_READ_SMALL);
    crossOverRet = TestShell041Record(SHELL041_CROSS_LEN);

    (VOID)LOS_DmesgClear();

    longRet1 = TestShell041Record(3000);

    longRet2 = TestShell041Record(5000);

    fullRet = TestShell041Record(150);

    readRet1 = LOS_DmesgRead(g_dmesg041Read, SHELL041_READ_LEN);
    readRecRet = TestShell041Record(100);

    readRet2 = LOS_DmesgRead(g_dmesg041Read, SHELL041_READ_LEN);
    overRecRet = TestShell041Record(200);

    edgeRet = TestShell041WriteUpToEnd();

    memRet = (INT32)LOS_DmesgMemSet(g_dmesg041Buf, SHELL041_TINY_SIZE);

    sizeRet = OsShellCmdDmesg(3, argvSize); /* 3:count of parameters */

    restoreRet = LOS_DmesgMemSet(NULL, KERNEL_LOG_BUF_SIZE);
    (VOID)LOS_DmesgClear();

    ICUNIT_ASSERT_EQUAL(setRet, LOS_OK, setRet);
    ICUNIT_ASSERT_EQUAL(crossRecRet, LOS_OK, crossRecRet);
    ICUNIT_ASSERT_EQUAL(crossReadRet, SHELL041_READ_SMALL, crossReadRet);
    ICUNIT_ASSERT_EQUAL(crossOverRet, LOS_OK, crossOverRet);
    ICUNIT_ASSERT_EQUAL(longRet1, LOS_OK, longRet1);
    ICUNIT_ASSERT_EQUAL(longRet2, LOS_OK, longRet2);
    ICUNIT_ASSERT_EQUAL(fullRet, LOS_OK, fullRet);
    ICUNIT_ASSERT_EQUAL(readRet1, SHELL041_READ_LEN, readRet1);
    ICUNIT_ASSERT_EQUAL(readRecRet, LOS_OK, readRecRet);
    ICUNIT_ASSERT_EQUAL(readRet2, SHELL041_READ_LEN, readRet2);
    ICUNIT_ASSERT_EQUAL(overRecRet, LOS_OK, overRecRet);
    ICUNIT_ASSERT_EQUAL(edgeRet, LOS_OK, edgeRet);
    ICUNIT_ASSERT_EQUAL(memRet, LOS_NOK, memRet);
    ICUNIT_ASSERT_EQUAL(sizeRet, LOS_NOK, sizeRet);
    ICUNIT_ASSERT_EQUAL(restoreRet, LOS_OK, restoreRet);

    return LOS_OK;
}

VOID ItLosShell041(VOID)
{
    TEST_ADD_CASE("ItLosShell041", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL_DMESG */
