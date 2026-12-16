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

/*
 * @tc.name      ItLosTrace021
 * @tc.desc      孤儿检测阳性验证（故意漏删 1 个）。
 * @tc.coverage scenario: 审计口径差值==1 且孤儿 identity 可定位(阳性对照)
 */

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 s1 = (UINT32)-1;
    UINT32 s2 = (UINT32)-1;
    UINT32 i;
    UINT32 validDeleteCnt = 0;
    UINT32 orphanCnt = 0;
    OfflineHead *head = NULL;
    TraceEventFrame *frames = NULL;
    UINT32 frameCnt = 0;

    /* 步骤1: 归一 */
    ret = TraceScnSessionBegin(TRACE_SEM_FLAG);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤2: 创建 S1/S2 */
    ret = LOS_SemCreate(1, &s1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemCreate(1, &s2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤3: Pend/Post 各一轮(使用帧不干扰 identity 过滤配对) */
    ret = LOS_SemPend(s1, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPost(s1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPend(s2, LOS_NO_WAIT);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ret = LOS_SemPost(s2);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤4: 删除 S1, 故意漏删 S2 */
    ret = LOS_SemDelete(s1);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 步骤5: Stop 后按 params[0]==LOS_OK 过滤有效 DELETE */
    LOS_TraceStop();
    head = LOS_TraceRecordGet();
    ICUNIT_GOTO_NOT_EQUAL(head, NULL, 0, EXIT);
    frames = TraceScnFrames(head, &frameCnt);
    ICUNIT_GOTO_NOT_EQUAL(frames, NULL, 0, EXIT);

    /* 5-1 SEM_CREATE==2(identity 分别==S1/S2) */
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_CREATE, s1), 1, s1, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_CREATE, s2), 1, s2, EXIT);
    ICUNIT_GOTO_EQUAL(TraceScnCount(frames, frameCnt, SEM_CREATE, TRACE_SCN_ID_ANY), 2, 2, EXIT);

    /* 5-2 有效 DELETE==1(identity==S1 且 ret==LOS_OK) */
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == SEM_DELETE) && (frames[i].params[0] == LOS_OK)) {
            validDeleteCnt++;
            ICUNIT_GOTO_EQUAL(frames[i].identity, s1, frames[i].identity, EXIT);
        }
    }
    ICUNIT_GOTO_EQUAL(validDeleteCnt, 1, validDeleteCnt, EXIT);

    /* 5-3 使用帧存在且不干扰配对统计 */
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SEM_PEND, s2, 0), -1, 0, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(TraceScnIndex(frames, frameCnt, SEM_POST, s2, 0), -1, 0, EXIT);

    /* 5-4 阳性对照判定: CREATE(2)−有效 DELETE(1)==1 且孤儿 identity 定位到 S2;
     * 差值为 0 则审计口径失效(用例失败) */
    for (i = 0; i < frameCnt; i++) {
        if ((frames[i].eventType == SEM_DELETE) && (frames[i].identity == s2) &&
            (frames[i].params[0] == LOS_OK)) {
            orphanCnt++;
        }
    }
    ICUNIT_GOTO_EQUAL(orphanCnt, 0, orphanCnt, EXIT); /* S2 无有效删除帧=孤儿在账面上 */

EXIT:
    /* 步骤7: 清理——补删 S2 恢复资源 */
    (VOID)LOS_SemDelete(s1);
    (VOID)LOS_SemDelete(s2);
    TraceScnSessionEnd();
    return LOS_OK;
}

VOID ItLosTrace021(VOID)
{
    TEST_ADD_CASE("ItLosTrace021", Testcase, TEST_LOS, TEST_FN_KERNELEXT_TRACE, TEST_LEVEL1, TEST_FUNCTION);
}
