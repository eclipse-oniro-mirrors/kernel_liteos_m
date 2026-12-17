/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted under the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 * conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO
 * EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* ItLosBox015 - boxB task create/exit churn from kernel context: five
 * OsFirstBoxTaskCreate rounds; each task prints, delays and exits. A leaked
 * pool TCB or kernel-stack node shows up as TSK_NO_MEMORY on the next
 * re-create, so every round must return LOS_OK. Ported from the demo's
 * HelloworldTask churn block; the entry parks on g_boxbStack in test builds,
 * so the churn task uses the dedicated g_boxbTestStack. */

#include "osTest.h"
#include "It_los_box.h"
#include "los_box_pri.h"
#include "los_task.h"
#include "boxes_conf.h"    /* LOS_BOXB_ID / LOS_BOXB_STACK_SIZE / g_boxbTestStack /
                            * boxBChurnEntry (usr_demo/tboxB/boxB_main.c, user mode) */

static UINT32 TestCase(VOID)
{
    TSK_INIT_PARAM_S churnParam = {0};
    UINT32 churnTid;
    UINT32 cycle;
    UINT32 ret;

    churnParam.pfnTaskEntry = (TSK_ENTRY_FUNC)boxBChurnEntry;
    churnParam.usTaskPrio = 0;
    churnParam.uwStackSize = LOS_BOXB_STACK_SIZE;    /* user stack size */
    churnParam.pcName = "boxBChurnTask";

    for (cycle = 0; cycle < 5; cycle++) {
        ret = OsFirstBoxTaskCreate(&churnTid, &churnParam, g_boxbTestStack,
                                   &g_userBoxCBArr[LOS_BOXB_ID]);
        ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
        (VOID)LOS_TaskDelay(600);   /* the churn task prints, delays 200ms, exits */
    }
    ICUNIT_ASSERT_EQUAL(cycle, 5U, cycle);
    return LOS_OK;
}

VOID ItLosBox015(VOID)
{
    TEST_ADD_CASE("ItLosBox015", TestCase, TEST_LOS, TEST_TASK, TEST_LEVEL1, TEST_FUNCTION);
}
