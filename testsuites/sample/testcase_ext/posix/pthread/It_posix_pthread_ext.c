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
 * Extension test cases split from It_posix_pthread.c: ItSuitePosixPthread() calls only cases that are not part of the
 * LINUX baseline. osTest.c reaches it through the extension entry points when LOSCFG_TEST_SUITE_EXTENSION is set.
 */
#include "It_posix_pthread.h"
#include "los_task_pri.h"

void ItSuitePosixPthreadExt(void)
{
    ItPosixPthread027();
    ItPosixPthread028();
    ItPosixPthread029();
    ItPosixPthread030();
    ItPosixPthread031();
    ItPosixPthread032();
    ItPosixPthread033();
    ItPosixPthread034();
    ItPosixPthread035();
    ItPosixPthread036();
    ItPosixPthread037();
    ItPosixPthread038();
    ItPosixPthread039();
    ItPosixPthread040();
    ItPosixPthread041();
    ItPosixPthread042();
    ItPosixPthread043();
#if defined(POSIX_BUG_20_PTHREAD_CANCEL_KEY_LEAK) && POSIX_BUG_20_PTHREAD_CANCEL_KEY_LEAK == 1
    ItPosixPthread044();
#endif
}
