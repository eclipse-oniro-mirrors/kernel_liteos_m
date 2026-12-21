/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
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
 * THIS SOFTWARE IS PROVIDED BY COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * 套件说明: BOX 侧 semaphore 用例聚合（sem/），全部用例仅在 boxA 用户态注册一次。
 * 编译门控: LOSCFG_TEST_POSIX_PTHREAD && LOSCFG_TEST_BOX_USR_EXT（sample/posix/BUILD.gn）。
 */

/* Header of the BOX-side semaphore cases (sem/).
 *
 * All cases run in boxA USER mode and are registered from one place only:
 * ItSuitePosixSem, called by ItSuiteLosBoxUsr (usr/box/It_los_boxA_usr.c).
 * The whole family is gated by Kconfig TEST_BOX_USR_EXT, so on every other
 * product none of these translation units is compiled. */
#ifndef IT_POSIX_SEM_H
#define IT_POSIX_SEM_H

#include "osTest.h"
#include "semaphore.h"
#include <errno.h>
#include <limits.h>
#include <time.h>

VOID ItPosixSem001(VOID);
VOID ItPosixSem002(VOID);
VOID ItPosixSem003(VOID);
VOID ItPosixSem004(VOID);
VOID ItSuitePosixSem(VOID);

#endif /* IT_POSIX_SEM_H */
