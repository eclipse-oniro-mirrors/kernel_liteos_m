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
 * Extension test cases split from It_posix_mutex.c: ItSuitePosixMutex() calls only cases that are not part of the
 * LINUX baseline. osTest.c reaches it through the extension entry points when LOSCFG_TEST_SUITE_EXTENSION is set.
 */
#include "It_posix_mutex.h"
#include <sched.h>

VOID ItSuitePosixMutexExt(void)
{
    ItPosixMux050();
    ItPosixMux051();
    ItPosixMux052();
    ItPosixMux053();
    ItPosixMux054();
    ItPosixMux055();
    ItPosixMux056();
    ItPosixMux057();
    ItPosixMux058();
    ItPosixMux076();
    ItPosixMux077();
    ItPosixMux078();
    ItPosixMux079();
    ItPosixMux080();
    ItPosixMux081();
    ItPosixMux082();
    ItPosixMux083();
    ItPosixMux084();
    ItPosixMux085();
    ItPosixMux086();
    ItPosixMux087();
    ItPosixMux088();
    ItPosixMux089();
    ItPosixMux090();
    ItPosixMux091();
    ItPosixMux092();
}
