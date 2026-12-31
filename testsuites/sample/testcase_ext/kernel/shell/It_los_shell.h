/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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

#ifndef IT_LOS_SHELL_H
#define IT_LOS_SHELL_H

#include "osTest.h"
#include "shell.h"
#include "shell_lk.h"
#include "dmesg.h"
#include "dmesg_pri.h"

/* Mirror shell_lk.c private defines (lines 43-48), not exported by any header. */
#define TRACE_EMG        0
#define TRACE_COMMON     1
#define TRACE_ERROR      2
#define TRACE_WARN       3
#define TRACE_INFO       4
#define TRACE_DEBUG      5

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

/* Mirror shell_lk.c: the default LK output hook (OsLkDefaultFunc), not declared by any header. */
extern VOID OsLkDefaultFunc(INT32 level, const CHAR *func, INT32 line, const CHAR *fmt, va_list ap);

extern VOID ItLosShell001(VOID);
extern VOID ItLosShell002(VOID);
extern VOID ItLosShell003(VOID);
extern VOID ItLosShell004(VOID);
VOID ItLosShell005(VOID);
VOID ItLosShell006(VOID);
VOID ItLosShell007(VOID);
VOID ItLosShell008(VOID);
VOID ItLosShell009(VOID);
VOID ItLosShell010(VOID);
VOID ItLosShell011(VOID);
VOID ItLosShell012(VOID);
VOID ItLosShell013(VOID);
VOID ItLosShell014(VOID);
VOID ItLosShell015(VOID);
VOID ItLosShell016(VOID);
VOID ItLosShell017(VOID);
VOID ItLosShell018(VOID);
VOID ItLosShell019(VOID);
VOID ItLosShell020(VOID);
VOID ItLosShell021(VOID);
VOID ItLosShell022(VOID);
VOID ItLosShell023(VOID);
VOID ItLosShell024(VOID);
VOID ItLosShell025(VOID);
VOID ItLosShell026(VOID);
VOID ItLosShell027(VOID);
VOID ItLosShell028(VOID);
VOID ItLosShell029(VOID);
VOID ItLosShell030(VOID);
VOID ItLosShell031(VOID);
VOID ItLosShell032(VOID);
VOID ItLosShell033(VOID);
VOID ItLosShell034(VOID);
VOID ItLosShell035(VOID);
VOID ItLosShell036(VOID);
VOID ItLosShell037(VOID);
VOID ItLosShell038(VOID);
VOID ItLosShell039(VOID);
VOID ItLosShell040(VOID);
VOID ItLosShell041(VOID);
VOID ItLosShell042(VOID);
VOID ItLosShell043(VOID);
VOID ItLosShell044(VOID);
VOID ItLosShell045(VOID);
VOID ItLosShell046(VOID);
VOID ItLosShell047(VOID);
VOID ItLosShell048(VOID);

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
#endif /* IT_LOS_SHELL_H */
