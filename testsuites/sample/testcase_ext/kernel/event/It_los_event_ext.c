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
 * Extension test cases split from It_los_event.c: ItSuiteLosEvent() calls only cases that are not part of the
 * LINUX baseline. osTest.c reaches it through the extension entry points when LOSCFG_TEST_SUITE_EXTENSION is set.
 */
#include "osTest.h"
#include "It_los_event.h"

VOID ItSuiteLosEventExt(VOID)
{
    ItLosEvent044(); /* LOS_EventCondWrite 契约一揽子(用例内 extern 声明,见文件头注) */
    ItLosEvent046(); /* EventCondRead 有限超时被 CondWrite 唤醒 */
    ItLosEvent047(); /* EventCondRead 等待超时 */
    ItLosEvent048(); /* EventCondRead 永久等待被唤醒 */
    ItLosEvent049(); /* 空闲(系统)任务上下文读事件 */
    ItLosEvent050(); /* LOS_EventPoll/LOS_EventClear 负参分支 */
#if (LOS_KERNEL_TEST_FULL == 1)
#if (LOS_KERNEL_HWI_TEST == 1)
    ItLosEvent045(); /* 中断上下文 EventCondRead */
#endif
#endif
}
