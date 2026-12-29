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
/* 用例简要描述: ItSmpLosSpin005 LOS_SpinUnlockNoSched 中断上下文安全解锁 */
#include "It_los_task.h"
#ifdef LOSCFG_KERNEL_SMP

static SPIN_LOCK_S g_spinLock;
static volatile UINT32 g_isrOk = 0;

static VOID HwiF05(UINT32 arg)
{
    TestHwiClear(HWI_NUM_TEST);
    LOS_SpinUnlockNoSched(&g_spinLock);   /* ISR 内安全解锁（不触发调度） */
    g_isrOk = 1;
}

static UINT32 Testcase(void)
{
    UINT32 ret;

    LOS_SpinInit(&g_spinLock);
    g_isrOk = 0;
    LOS_SpinLock(&g_spinLock);         /* 主任务持锁 */

    TestHwiClear(HWI_NUM_TEST);
    ret = LOS_HwiCreate(HWI_NUM_TEST, 1, 0, (HWI_PROC_FUNC)HwiF05, NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#ifdef LOSCFG_KERNEL_SMP
    ret = LOS_HwiSetAffinity(HWI_NUM_TEST, CPUID_TO_AFFI_MASK(ArchCurrCpuid()));
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#endif

    TestHwiTrigger(HWI_NUM_TEST);
    ICUNIT_ASSERT_EQUAL(g_isrOk, 1, g_isrOk);       /* ISR 内安全完成解锁 */
    ICUNIT_ASSERT_EQUAL(LOS_SpinHeld(&g_spinLock), FALSE, LOS_SpinHeld(&g_spinLock));

    TestHwiDelete(HWI_NUM_TEST);
    return LOS_OK;
}

VOID ItSmpLosSpin005(void)
{
    TEST_ADD_CASE("ItSmpLosSpin005", Testcase, TEST_LOS, TEST_FN_KERNEL_TASKMGMT, TEST_LEVEL2, TEST_FUNCTION);
}
#endif

