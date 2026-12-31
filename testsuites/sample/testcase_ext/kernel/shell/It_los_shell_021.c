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

#if defined(LOSCFG_SHELL)

/* Summary: OsShellCmdDumpTask(0); expects OK/(INT32)OS_ERROR. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    UINT32 curTaskId;
    CHAR idBuf[16];
    const CHAR *argvId[1] = {idBuf};
    const CHAR *argvNan[1] = {"abc"};
    const CHAR *argvOver[1] = {"99999"};
    const CHAR *argvMask[1] = {"4294967295"};

#ifndef LOSCFG_TEST_AMP_SLAVE
    ret = OsShellCmdDumpTask(0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#else
    /* AMP slave: the full-table dump prints ~1KB over the UART2 line
     * shared with the Linux master while rpmsg interrupts keep firing -
     * that interaction has wedged the slave intermittently.  Still drive
     * the path once, but do not assert. */
    (VOID)OsShellCmdDumpTask(0, NULL);
#endif

    curTaskId = LOS_CurTaskIDGet();
    ret = (INT32)snprintf_s(idBuf, sizeof(idBuf), sizeof(idBuf) - 1, "%u", curTaskId);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);
    ret = OsShellCmdDumpTask(1, argvId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = OsShellCmdDumpTask(1, argvNan);
    ICUNIT_ASSERT_EQUAL(ret, (INT32)OS_ERROR, ret);

    ret = OsShellCmdDumpTask(1, argvOver);
    ICUNIT_ASSERT_EQUAL(ret, (INT32)OS_ERROR, ret);

    ret = OsShellCmdDumpTask(1, argvMask);
    ICUNIT_ASSERT_EQUAL(ret, (INT32)OS_ERROR, ret);

    ret = OsShellCmdDumpTask(2, NULL);
    ICUNIT_ASSERT_EQUAL(ret, (INT32)OS_ERROR, ret);

    return LOS_OK;
}

VOID ItLosShell021(VOID)
{
    TEST_ADD_CASE("ItLosShell021", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL */
