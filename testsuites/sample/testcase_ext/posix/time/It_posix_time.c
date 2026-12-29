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

#include "It_posix_time.h"

VOID ItSuitePosixTime(void)
{
    dprintf("*********** Begin sample posix time test ************\n");
    ItPosixTime001();
    ItPosixTime002();
    ItPosixTime003();
    ItPosixTime004();
    ItPosixTime005();
    ItPosixTime006();
    ItPosixTime007();
    ItPosixTime008();
    ItPosixTime009();
    ItPosixTime010();
    ItPosixTime011();
    ItPosixTime012();
    ItPosixTime013();
    ItPosixTime014();
    ItPosixTime015();
    ItPosixTime016();
    ItPosixTime017();
    ItPosixTime018();
    ItPosixTime019();
    ItPosixTime020();
    ItPosixTime021();
    ItPosixTime022();
    ItPosixTime023();
    ItPosixTime024();
    ItPosixTime025();
    ItPosixTime026();
    ItPosixTime027();
    ItPosixTime028();
    ItPosixTime029();
    ItPosixTime030();
    ItPosixTime031();
    ItPosixTime032();
    ItPosixTime033();
    ItPosixTime034();
    ItPosixTime035();
    ItPosixTime036();
    ItPosixTime037();
    ItPosixTime038();
    ItPosixTime039();
#if defined(POSIX_BUG_28_TIMER_GET_NOVALID) && POSIX_BUG_28_TIMER_GET_NOVALID == 1
    /* BUG 宏见 bug_isolate.h: 修复前隔离(不注册不执行), 修复后置 1 恢复 */
    ItPosixTime040();
#endif
    ItPosixTime041();
    ItPosixTime042();
    ItPosixTime043();
    ItPosixTime044();
    ItPosixTime045();
    ItPosixTime046();
    ItPosixTime047();
    ItPosixTime048();
}
