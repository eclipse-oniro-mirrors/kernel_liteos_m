/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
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

#include "osTest.h"
#include "It_los_swtmr.h"

static VOID SwtmrApi002Func(UINTPTR arg)
{
    g_testCount++;
}

/* Summary: SWTMR_CREATE/SwtmrDelete(0); expects OK/SWTMR_INTERVAL_NOT/SWTMR_MODE_INVALID/... */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 swTmrID;

    g_testCount = 0;

    /* interval == 0 */
    ret = LOS_SWTMR_CREATE(0, LOS_SWTMR_MODE_ONCE | LOS_SWTMR_ALIGN_FLAG, SwtmrApi002Func, &swTmrID, 0xffff);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SWTMR_INTERVAL_NOT_SUITED, ret);

    /* invalid mode */
    ret = LOS_SWTMR_CREATE(4, 3, SwtmrApi002Func, &swTmrID, 0xffff);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SWTMR_MODE_INVALID, ret);

    /* NULL handler */
    ret = LOS_SWTMR_CREATE(4, LOS_SWTMR_MODE_ONCE | LOS_SWTMR_ALIGN_FLAG, NULL, &swTmrID, 0xffff);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SWTMR_PTR_NULL, ret);

    /* NULL swtmrId */
    ret = LOS_SWTMR_CREATE(4, LOS_SWTMR_MODE_ONCE | LOS_SWTMR_ALIGN_FLAG, SwtmrApi002Func, NULL, 0xffff);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_SWTMR_RET_PTR_NULL, ret);

    /* valid creation after errors */
    ret = LOS_SWTMR_CREATE(4, LOS_SWTMR_MODE_ONCE | LOS_SWTMR_ALIGN_FLAG, SwtmrApi002Func, &swTmrID, 0xffff);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_SwtmrDelete(swTmrID);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    return LOS_OK;
}

VOID ItLosSwtmrApi002(VOID)
{
    TEST_ADD_CASE("ItLosSwtmrApi002", Testcase, TEST_LOS, TEST_FN_KERNEL_SWTMR, TEST_LEVEL1, TEST_FUNCTION);
}
