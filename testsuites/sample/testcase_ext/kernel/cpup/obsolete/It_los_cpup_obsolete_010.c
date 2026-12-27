/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2022 Huawei Device Co., Ltd. All rights reserved.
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
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * 用例简要描述: LOS_TaskInfoMonitor(los_task.h 对外接口)经 OsGetAllTskInfo →
 * GetAllTskCpupInfo 触达任务级 CPUP 统计聚合路径:
 * 1) F-Pos: cpup 运行态下 LOS_TaskInfoMonitor → LOS_OK,
 *    覆盖 GetAllTskCpupInfo 三档 CPUP 数组分配/填充主路径 + 任务信息表打印;
 * 2) F-Pos: 系统级/历史档(含旧实现独有的 CPUP_LESS_THAN_1S)查询抽样, 确认统计窗口数据有效性。
 * (旧实现没有 Start/Stop, 对应的 F-Inv 段落不适用。) */

#include "It_los_cpup_obsolete.h"
#include "los_task.h"

#if defined(LOSCFG_BASE_CORE_CPUP) && defined(LOSCFG_OBSOLETE_API)

static UINT32 TestCase010(VOID)
{
    UINT32 ret;
    UINT32 usage;

    /* F-Pos: 运行态监控聚合成功(打印任务表 + 三档 CPUP 数组填充) */
    ret = LOS_TaskInfoMonitor();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* F-Pos: 统计窗口数据有效性抽样 */
    usage = LOS_SysCpuUsage();
    ICUNIT_ASSERT_WITHIN_EQUAL(usage, 0, LOS_CPUP_PRECISION, usage);

    ret = LOS_HistorySysCpuUsage(CPUP_IN_1S);
    ICUNIT_ASSERT_WITHIN_EQUAL(ret, 0, LOS_CPUP_PRECISION, ret);

    ret = LOS_HistorySysCpuUsage(CPUP_LESS_THAN_1S);
    ICUNIT_ASSERT_WITHIN_EQUAL(ret, 0, LOS_CPUP_PRECISION, ret);

    return LOS_OK;
}

VOID ItLosCpupObsolete010(VOID)
{
    TEST_ADD_CASE("ItLosCpupObsolete010", TestCase010, TEST_LOS, TEST_FN_KERNEL_CPUP, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
