/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

#ifndef _ICUNIT_FILTER_H
#define _ICUNIT_FILTER_H

#include "iCunit.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

#ifdef LOSCFG_TEST_CASE_FILTER

extern iUINT32 IcFilterHit(const iCHAR *caseName);

extern void IcFilterReportNotFound(void);

extern iUINT32 IcResumeHit(const iCHAR *caseName);

extern void IcResumeReport(void);

extern iUINT32 IcSkipHit(const iCHAR *caseName);

extern void IcSkipReport(void);

extern iUINT32 g_crashResult;

#else /* !LOSCFG_TEST_CASE_FILTER */

#define g_crashResult 0

static inline iUINT32 IcFilterHit(const iCHAR *caseName)
{
    (void)caseName;
    return TRUE;
}

static inline void IcFilterReportNotFound(void)
{
}

static inline iUINT32 IcResumeHit(const iCHAR *caseName)
{
    (void)caseName;
    return TRUE;
}

static inline void IcResumeReport(void)
{
}

static inline iUINT32 IcSkipHit(const iCHAR *caseName)
{
    (void)caseName;
    return TRUE;
}

static inline void IcSkipReport(void)
{
}

#endif /* LOSCFG_TEST_CASE_FILTER */

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */

#endif /* _ICUNIT_FILTER_H */
