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

#include "It_los_swtmr.h"

static volatile int g_swtmr122CbCount = 0;

static void SwtmrHandler122(UINT32 arg)
{
    g_swtmr122CbCount++;
}

/* Summary: SWTMR_CREATE/SwtmrStart/SwtmrStop/SwtmrDelete(2); expects OK, countBefore!=0. */
static UINT32 Testcase(void)
{
    UINT32 ret;
    UINT32 swtmrId;
    int countBefore;

    g_swtmr122CbCount = 0;

    ret = LOS_SWTMR_CREATE(2, LOS_SWTMR_MODE_PERIOD | LOS_SWTMR_ALIGN_FLAG, (SWTMR_PROC_FUNC)SwtmrHandler122, &swtmrId, 0xffff);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_SwtmrStart(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT_STOP);

    LOS_TaskDelay(5);

    countBefore = g_swtmr122CbCount;
    ICUNIT_GOTO_NOT_EQUAL(countBefore, 0, countBefore, EXIT_STOP);

    ret = LOS_SwtmrStop(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT_STOP);

    ret = LOS_SwtmrDelete(swtmrId);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT_STOP);

    LOS_TaskDelay(5);

    ICUNIT_ASSERT_EQUAL(g_swtmr122CbCount, countBefore, g_swtmr122CbCount);

    return LOS_OK;

EXIT_STOP:
    LOS_SwtmrStop(swtmrId);
    LOS_SwtmrDelete(swtmrId);
EXIT:
    return LOS_NOK;
}

VOID ItLosSwtmr122(void)
{
    TEST_ADD_CASE("ItLosSwtmr122", Testcase, TEST_LOS, TEST_FN_KERNEL_SWTMR, TEST_LEVEL2, TEST_FUNCTION);
}
