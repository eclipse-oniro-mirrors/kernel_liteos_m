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

/* Summary: OsShellCmdFree/OsShellCmdWaterLine(0); expects OK/(UINT32)OS_ERROR. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    const CHAR *argvK[1] = {"-k"};
    const CHAR *argvM[1] = {"-m"};
    const CHAR *argvX[1] = {"-x"};
    const CHAR *argv2[2] = {"free", "-k"};

    ret = OsShellCmdFree(0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = OsShellCmdFree(1, argvK);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = OsShellCmdFree(1, argvM);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = OsShellCmdFree(1, argvX);
    ICUNIT_ASSERT_EQUAL(ret, (UINT32)OS_ERROR, ret);

    ret = OsShellCmdFree(2, argv2);
    ICUNIT_ASSERT_EQUAL(ret, (UINT32)OS_ERROR, ret);

#ifdef LOSCFG_MEM_WATERLINE
    ret = OsShellCmdWaterLine(0, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = OsShellCmdWaterLine(1, argvK);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = OsShellCmdWaterLine(1, argvM);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = OsShellCmdWaterLine(1, argvX);
    ICUNIT_ASSERT_EQUAL(ret, (UINT32)OS_ERROR, ret);

    ret = OsShellCmdWaterLine(2, argv2);
    ICUNIT_ASSERT_EQUAL(ret, (UINT32)OS_ERROR, ret);
#endif

    return LOS_OK;
}

VOID ItLosShell016(VOID)
{
    TEST_ADD_CASE("ItLosShell016", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL */
