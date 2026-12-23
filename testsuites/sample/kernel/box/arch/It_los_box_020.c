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

/* 用例简要描述: BoxMpuSwitch 三形态直调：NULL 清除臂、活 boxCB 装载臂（g_userBoxCBArr 扫描）、合成非 NAPOT 布局 park 臂 */

#include "osTest.h"
#include "los_box_pri.h"

static UINT32 TestCase(VOID)
{
    /* 刻意非 NAPOT 布局: 300 字节非 2 的幂, ENTRY_SET 将槽位置 OFF 而非装载 */
    static UINT8 textScratch[300];
    static UINT8 dataScratch[300];
    static LosBoxCB syn;
    LosBoxCB *boxCB = NULL;
    UINT32 idx;

    /* 1. NULL arm: clear the three dynamic slots. */
    BoxMpuSwitch(NULL);

    /* 2. 活 boxCB 装载臂：扫描 g_userBoxCBArr 首个 INIT 箱（无活箱时由形态 3 兜底） */
    for (idx = 0; idx < LOSCFG_BASE_BOX_MAX_LIMIT; idx++) {
        if (BOX_IS_INIT(g_userBoxCBArr[idx].boxStatus) &&
            (g_userBoxCBArr[idx].layout[0].boxTextStartAddr != 0) &&
            (g_userBoxCBArr[idx].layout[0].boxTextEndAddr >
             g_userBoxCBArr[idx].layout[0].boxTextStartAddr)) {
            boxCB = &g_userBoxCBArr[idx];
            break;
        }
    }
    if (boxCB != NULL) {
        BoxMpuSwitch(boxCB);
    }

    /* 3. synthetic non-NAPOT arm: park path (no U-mode access granted). */
    syn.layout[0].boxTextStartAddr = (UINTPTR)textScratch;
    syn.layout[0].boxTextEndAddr = (UINTPTR)(textScratch + sizeof(textScratch));
    syn.layout[0].boxDataStartAddr = (UINTPTR)dataScratch;
    syn.layout[0].boxDataEndAddr = (UINTPTR)(dataScratch + sizeof(dataScratch));
    BoxMpuSwitch(&syn);

    return LOS_OK;
}

VOID ItLosBox020(VOID)
{
    TEST_ADD_CASE("ItLosBox020", TestCase, TEST_LOS, TEST_TASK, TEST_LEVEL1, TEST_FUNCTION);
}
