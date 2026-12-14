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

#ifndef _LOS_BUILDDEF_TARGET_H
#define _LOS_BUILDDEF_TARGET_H

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#ifndef LITE_OS_SEC_ALW_INLINE
#define LITE_OS_SEC_ALW_INLINE                  __attribute__((always_inline))
#endif

#ifndef LITE_OS_SEC_TEXT
#define LITE_OS_SEC_TEXT                        __attribute__((section(".kernel.text")))
#endif

#ifndef LITE_OS_SEC_TEXT_MINOR
#define LITE_OS_SEC_TEXT_MINOR                  __attribute__((section(".kernel.text")))
#endif

#ifndef LITE_OS_SEC_TEXT_INIT
#define LITE_OS_SEC_TEXT_INIT                   __attribute__((section(".kernel.text")))
#endif

#ifndef LITE_OS_SEC_KEEP_TEXT_ITCM
#define LITE_OS_SEC_KEEP_TEXT_ITCM              __attribute__((section(".itcm.kernel.text")))
#endif

#ifndef LITE_OS_SEC_DATA
#define LITE_OS_SEC_DATA                        __attribute__((section(".kernel.data")))
#endif

#ifndef LITE_OS_SEC_DATA_INIT
#define LITE_OS_SEC_DATA_INIT                   __attribute__((section(".kernel.data")))
#endif

#ifndef LITE_OS_SEC_BSS
#define LITE_OS_SEC_BSS                         __attribute__((section(".kernel.bss"))) 
#endif

#ifndef LITE_OS_SEC_BSS_MINOR
#define LITE_OS_SEC_BSS_MINOR                   __attribute__((section(".kernel.bss")))
#endif

#ifndef LITE_OS_SEC_BSS_INIT
#define LITE_OS_SEC_BSS_INIT                    __attribute__((section(".kernel.bss")))
#endif

#ifndef LITE_OS_SEC_TEXT_USRROM
#define LITE_OS_SEC_TEXT_USRROM                 __attribute__((section(".usrtcm.text")))
#endif

#ifndef LITE_OS_SEC_RODATA_USRSPACE
#define LITE_OS_SEC_RODATA_USRSPACE             __attribute__((section(".usr.ro.data")))
#endif

#ifndef LITE_OS_SEC_WEAK
#define LITE_OS_SEC_WEAK                        __attribute__((weak))
#endif

#ifndef LITE_OS_SEC_BOX_RESSPACE
#define LITE_OS_SEC_BOX_RESSPACE                __attribute__((section(".box.res")))
#endif

#ifndef LITE_OS_SEC_BOX_COMMSPACE
#define LITE_OS_SEC_BOX_COMMSPACE              __attribute__((section(".usr.text")))

#endif

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* */