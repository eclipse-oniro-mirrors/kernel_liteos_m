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

/* 用例简要描述: 裸 ecall 分发面守卫：越界调用号（171/255）与在表空槽（3/100）返回 0xFFFFFFFF，随后魔数探针复核通道存活 */

#include "osTest.h"
#include "syscalls.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

#if defined(__riscv)
/* RISCV-only: raw ecall 探测走 RISCV veneer 协议（a7=调用号/a0=返回值），ARM SVC veneer 协议不同，ARM 板不注册 */

/* Mirrors LOSCFG_SYSCALL_NUM in syscalls_num.h (usr 不可见): >= 该值即越界 */
#define USR_SYSCALL_NUM_LIMIT 171U

/* Raw ecall 按 veneer 协议: 调用号在 a7, 结果在 a0, NULL fn 时 t0 不用 */
static UINT32 RawSyscallNum(UINT32 num)
{
    register UINT32 a0 asm("a0") = 0;
    register UINT32 a7 asm("a7") = num;

    asm volatile("ecall" : "+r"(a0) : "r"(a7) : "memory");
    return a0;
}

static UINT32 TestCase(VOID)
{
    UINT32 r;

    /* first out-of-range number (== table capacity) */
    r = RawSyscallNum(USR_SYSCALL_NUM_LIMIT);
    ICUNIT_ASSERT_EQUAL(r, 0xFFFFFFFFU, r);

    /* far end of the reserved number area */
    r = RawSyscallNum(255U);
    ICUNIT_ASSERT_EQUAL(r, 0xFFFFFFFFU, r);

    /* in-range but unassigned TASK-range slot (3) */
    r = RawSyscallNum(3U);
    ICUNIT_ASSERT_EQUAL(r, 0xFFFFFFFFU, r);

    /* in-range but unassigned gap between sem (84) and printstr (130) */
    r = RawSyscallNum(100U);
    ICUNIT_ASSERT_EQUAL(r, 0xFFFFFFFFU, r);

    /* the channel must still work after the guard probes */
    r = LOS_OffsetTest(1, 2, 3, 4, 5, 6, 7, 8);
    ICUNIT_ASSERT_EQUAL(r, 0x12345678U, r);

    return LOS_OK;
}
#endif /* __riscv */

VOID ItLosBoxUsrMisc007(VOID)
{
#if defined(__riscv)
    TEST_ADD_CASE("ItLosBoxUsrMisc007", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
