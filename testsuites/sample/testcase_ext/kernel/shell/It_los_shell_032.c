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
#include "magickey.h"

#if defined(LOSCFG_SHELL) && defined(LOSCFG_ENABLE_MAGICKEY)

#define MAGIC_KEY_CTRL_R 0x12
#define MAGIC_KEY_CTRL_T 0x14
#define MAGIC_KEY_CTRL_Z 0x1a
#define MAGIC_KEY_CTRL_E 0x05

/* Summary: Shell; expects OK/1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;

    ret = CheckMagicKey(MAGIC_KEY_CTRL_R);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);

    ret = CheckMagicKey(MAGIC_KEY_CTRL_Z);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);

    ret = CheckMagicKey(MAGIC_KEY_CTRL_T);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);

    ret = CheckMagicKey(MAGIC_KEY_CTRL_E);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);

    ret = CheckMagicKey(MAGIC_KEY_CTRL_R);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);

    ret = CheckMagicKey(MAGIC_KEY_CTRL_Z);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = CheckMagicKey('a');
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    return LOS_OK;
}

VOID ItLosShell032(VOID)
{
    TEST_ADD_CASE("ItLosShell032", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL && LOSCFG_ENABLE_MAGICKEY */
