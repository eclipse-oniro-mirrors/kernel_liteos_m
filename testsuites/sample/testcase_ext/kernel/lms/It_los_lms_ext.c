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
 * Extension test cases split from It_los_lms.c: ItSuiteLosLms() calls only cases that are not part of the
 * LINUX baseline. osTest.c reaches it through the extension entry points when LOSCFG_TEST_SUITE_EXTENSION is set.
 */
#include "It_los_lms.h"

extern VOID testPoolInit(void);

VOID ItSuiteLosLmsExt(void)
{
    (VOID)LOS_MemDeInit(g_testLmsPool);
    (VOID)LOS_MemDeInit(g_lmsSandboxBuf);
    testPoolInit();
    ItLosLms025();
    ItLosLms026();
    ItLosLms027();
#if !(defined(LOSCFG_KERNEL_MEM_BESTFIT) && defined(LOSCFG_MEM_DEBUG))
    ItLosLms028();
#endif
    ItLosLms029();
    ItLosLms030();
    ItLosLms031();
    ItLosLms032();
    ItLosLms033();
    ItLosLms034();
    ItLosLms035();
    ItLosLms036();
    ItLosLms037();
    ItLosLms038();
    ItLosLms039();
    ItLosLms040();
    (VOID)LOS_MemDeInit(g_testLmsPool);
    (VOID)LOS_MemDeInit(g_lmsSandboxBuf);
}
