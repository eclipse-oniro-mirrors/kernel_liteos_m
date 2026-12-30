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


#if defined(LOSCFG_SHELL_LK)

/* Summary: LkPrint(TRACE_ERROR); expects OK. */
static UINT32 Testcase(VOID)
{
#ifdef LOSCFG_SHELL_DMESG
    UINT32 ret;
#endif

    LOS_LkPrint(TRACE_ERROR, "ItLosShell009", __LINE__, "lk error path %d\n", 1);

    LOS_LkPrint(TRACE_EMG, "ItLosShell009", __LINE__, "lk emg path %d\n", 2);

#ifndef LOSCFG_SHELL_DMESG
    return LOS_OK;
#else
    ret = LOS_DmesgLvSet(TRACE_DEBUG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    LOS_LkPrint(TRACE_WARN, "ItLosShell009", __LINE__, "dmesg record path %d\n", 3);

    LOS_LkPrint(TRACE_DEBUG, "ItLosShell009", __LINE__, "dmesg debug path %d\n", 4);

    return LOS_OK;

EXIT:
    (VOID)LOS_DmesgLvSet(TRACE_ERROR);
    return LOS_OK;
#endif
}

VOID ItLosShell009(VOID)
{
    TEST_ADD_CASE("ItLosShell009", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}
#endif /* LOSCFG_SHELL_LK */
