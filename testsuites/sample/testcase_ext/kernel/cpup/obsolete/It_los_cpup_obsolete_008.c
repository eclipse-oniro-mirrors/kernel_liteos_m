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


#include "It_los_cpup_obsolete.h"

#if defined(LOSCFG_BASE_CORE_CPUP) && defined(LOSCFG_OBSOLETE_API)
/* 用例简要描述: UsageMonitor 三档成功; (IRQ 统计开启时) OsCpupDaemonInit 幂等 */
static UINT32 TestCase008(VOID)
{
    UINT32 ret;

#ifdef LOSCFG_CPUP_INCLUDE_IRQ
    /* F-Pos: 守护初始化重复调用幂等,不报错(仅 IRQ 统计开启时存在) */
    ret = OsCpupDaemonInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = OsCpupDaemonInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
#endif

    /* 让统计跑几个 tick */
    (VOID)LOS_TaskDelay(3); /* 3, delay ticks */

    /* F-Nor: 系统级三档 mode 监控全部成功 */
    ret = LOS_CpupUsageMonitor(SYS_CPU_USAGE, CPUP_IN_10S, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_CpupUsageMonitor(SYS_CPU_USAGE, CPUP_IN_1S, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_CpupUsageMonitor(SYS_CPU_USAGE, CPUP_LESS_THAN_1S, 0);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

#ifdef LOSCFG_CPUP_INCLUDE_IRQ
    /* F-Pos: IRQ 统计数组基址非空 */
    ICUNIT_ASSERT_NOT_EQUAL(OsGetIrqCpupArrayBase(), NULL, 0);
#endif

    return LOS_OK;
}

VOID ItLosCpupObsolete008(VOID)
{
    TEST_ADD_CASE("ItLosCpupObsolete008", TestCase008, TEST_LOS, TEST_FN_KERNEL_CPUP, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
