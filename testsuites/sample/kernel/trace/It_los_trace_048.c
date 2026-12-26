/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

#include "osTest.h"
#include "It_los_trace.h"
#include "It_los_trace_scn.h"

#if (LOSCFG_SHELL == 1)

/*
 * @tc.name      ItLosTrace048
 * @tc.desc      trace 命令包装函数 argc 分支直调。
 * @tc.coverage branch: los_trace.c OsShellCmdTraceStart/Stop/Reset 的 argc>=1 Usage 分支(经真实 shell 派发不可达的回归防线)
 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    static const CHAR *argvOne[] = { "x" };

    /* 步骤1: Start 无参正常路径 */
    ret = OsShellCmdTraceStart(0, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: Start 超参分支(argc>=1 → Usage + OS_ERROR) */
    ret = OsShellCmdTraceStart(1, argvOne); /* 1: 超参 */
    ICUNIT_GOTO_EQUAL(ret, OS_ERROR, ret, EXIT);

    /* 步骤3: Stop 超参/无参 */
    ret = OsShellCmdTraceStop(1, argvOne); /* 1: 超参 */
    ICUNIT_GOTO_EQUAL(ret, OS_ERROR, ret, EXIT);
    ret = OsShellCmdTraceStop(0, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: Reset 超参/无参 */
    ret = OsShellCmdTraceReset(1, argvOne); /* 1: 超参 */
    ICUNIT_GOTO_EQUAL(ret, OS_ERROR, ret, EXIT);
    ret = OsShellCmdTraceReset(0, NULL);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤5: 清理——恢复默认态 */
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    ret = LOS_TraceStart();
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    return LOS_OK;

EXIT:
    LOS_TraceEventMaskSet(TRACE_DEFAULT_MASK);
    (VOID)LOS_TraceStart();
    return LOS_OK;
}
#endif /* LOSCFG_SHELL */

VOID ItLosTrace048(VOID)
{
#if (LOSCFG_SHELL == 1)
    TEST_ADD_CASE("ItLosTrace048", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
