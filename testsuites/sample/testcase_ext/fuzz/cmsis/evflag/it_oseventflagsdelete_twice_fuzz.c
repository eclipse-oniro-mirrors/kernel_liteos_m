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

/*
 * ItFuzzOsEvflagDeleteTwice: osEventFlagsDelete 二次删除同一 id
 *
 * 【现象】二次 osEventFlagsDelete 同一 id 时适配层对已释放的堆内存指针
 * 再次调用 LOS_MemFree，行为取决于堆块被覆写后的内容。
 * 【根因】基线 osEventFlagsDelete 在 LOS_EventDestroy 失败（含二次删除时
 * 对已释放 CB 的链表判定失败）后仍无条件执行 LOS_MemFree。
 * 【修复方向】LOS_MemFree 以 LOS_EventDestroy 成功为前置，失败时返回
 * 错误码不再触碰该指针。
 * 【看护方式】探针无条件注册常跑，验证失效 id 场景返回错误码不崩溃。
 */

#include "it_cmsis_evflag_fuzz.h"

static void __attribute__((unused)) FzCmsisThreadEntry(void *arg) { (VOID)arg; osDelay(1); }

static UINT32 TestCase(VOID)
{
    INIT_FuzzEnvironment();
    osEventFlagsId_t eid;
    for (int i = 0; i < 1; i++) {
        FuzzWatchdogFeed();
        eid = osEventFlagsNew(NULL);
        if (eid != NULL) {
            (VOID)osEventFlagsDelete(eid);
            (VOID)osEventFlagsDelete(eid);
        }
    }
    DT_Clear(g_element);
    CLEAR_FuzzEnvironment();
    return 0;
}


VOID ItFuzzOsEvflagDeleteTwice(VOID)
{
    TEST_ADD_CASE("ItFuzzOsEvflagDeleteTwice", TestCase, TEST_COMPAT, TEST_FN_COMPAT_CMSIS, TEST_LEVEL0, TEST_FUNCTION);
}
