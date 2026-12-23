/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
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

/* 用例简要描述: LOS_OffsetTest 错误路径：非 (1..8) 入参返回 0xDEAD0000 与 a5/a8 编码位的组合，逐字节验证 8 参数 ecall 回传完整性 */

#include "osTest.h"
#include "syscalls.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

static UINT32 TestCase(VOID)
{
    UINT32 r;

    /* a1 only wrong (a5=5, a8=8): only the encoding bytes appear */
    r = LOS_OffsetTest(2, 2, 3, 4, 5, 6, 7, 8);
    ICUNIT_ASSERT_EQUAL(r, 0xDEAD0508U, r);

    /* a5/a8 各自带错值: 两槽位须各自落位(a5->bits 15:8, a8->bits 7:0) */
    r = LOS_OffsetTest(1, 2, 3, 4, 0x51, 6, 7, 0xE8);
    ICUNIT_ASSERT_EQUAL(r, 0xDEAD51E8U, r);

    /* everything wrong: same formula, (9 << 8) | 9 */
    r = LOS_OffsetTest(9, 9, 9, 9, 9, 9, 9, 9);
    ICUNIT_ASSERT_EQUAL(r, 0xDEAD0909U, r);

    /* regression: the magic path still answers after the error probes */
    r = LOS_OffsetTest(1, 2, 3, 4, 5, 6, 7, 8);
    ICUNIT_ASSERT_EQUAL(r, 0x12345678U, r);

    return LOS_OK;
}

VOID ItLosBoxUsrMisc011(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrMisc011", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
