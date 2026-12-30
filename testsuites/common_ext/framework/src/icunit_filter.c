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

#include "icunit_filter.h"
#include "icunit_resume.h"
#include <string.h>

iUINT32 g_crashResult = 0;

static const iCHAR *g_resumeFromCase = ICUNIT_RESUME_CASE;
static iUINT32 g_resumePassed = 0;
static iUINT32 g_resumeFound = 0;

#define ICUNIT_RESUME_ENABLED (g_resumeFromCase != NULL)

iUINT32 IcResumeHit(const iCHAR *caseName)
{
    if (!ICUNIT_RESUME_ENABLED) {
        return TRUE;
    }
    if (g_resumePassed) {
        return TRUE;
    }
    if (strcmp(caseName, g_resumeFromCase) == 0) {
        g_resumePassed = 1;
        g_resumeFound = 1;
        g_crashResult++;
        dprintf("  [Crash-Skip]-%s (resume point, skipped)\n", caseName);
        return FALSE;
    }
    return FALSE;
}

void IcResumeReport(void)
{
    if (!ICUNIT_RESUME_ENABLED) {
        return;
    }
    if (!g_resumeFound) {
        dprintf("[Resume] point '%s' not found (wrong name or not compiled in)\n",
                g_resumeFromCase);
    } else {
        dprintf("[Resume] resumed from after '%s'\n", g_resumeFromCase);
    }
}

#define ICUNIT_SKIP_ENTRY(name) name,
static const iCHAR *g_skipList[] = {
#include "icunit_case_skip.h"
    NULL
};
#undef ICUNIT_SKIP_ENTRY

#define ICUNIT_SKIP_COUNT (sizeof(g_skipList) / sizeof(g_skipList[0]) - 1)

static iUINT32 g_skipMatchedFlag[ICUNIT_SKIP_COUNT + 1];

iUINT32 IcSkipHit(const iCHAR *caseName)
{
    iUINT16 i;

    for (i = 0; i < (iUINT16)ICUNIT_SKIP_COUNT; i++) {
        if (strcmp(g_skipList[i], caseName) == 0) {
            g_skipMatchedFlag[i] = TRUE;
            dprintf("  [Skip]-%s (in skip list, skipped)\n", caseName);
            return FALSE;
        }
    }
    return TRUE;
}

void IcSkipReport(void)
{
    iUINT16 i;

    for (i = 0; i < (iUINT16)ICUNIT_SKIP_COUNT; i++) {
        if (!g_skipMatchedFlag[i]) {
            dprintf("[Skip] not found: %s (wrong name, not compiled in, or filtered before skip check)\n",
                    g_skipList[i]);
        }
    }
}

#define ICUNIT_FILTER_ENTRY(name) name,
static const iCHAR *g_filterList[] = {
#include "icunit_case_filter.h"
    NULL
};
#undef ICUNIT_FILTER_ENTRY

#define ICUNIT_FILTER_COUNT (sizeof(g_filterList) / sizeof(g_filterList[0]) - 1)

static iUINT32 g_filterMatchedFlag[ICUNIT_FILTER_COUNT + 1];

iUINT32 IcFilterHit(const iCHAR *caseName)
{
    iUINT16 i;

    if (ICUNIT_FILTER_COUNT == 0) {
        return TRUE;
    }
    for (i = 0; i < (iUINT16)ICUNIT_FILTER_COUNT; i++) {
        if (strcmp(g_filterList[i], caseName) == 0) {
            g_filterMatchedFlag[i] = TRUE;
            return TRUE;
        }
    }
    return FALSE;
}

void IcFilterReportNotFound(void)
{
    iUINT16 i;

    for (i = 0; i < (iUINT16)ICUNIT_FILTER_COUNT; i++) {
        if (!g_filterMatchedFlag[i]) {
            dprintf("[Filter] not found: %s (not compiled in or wrong name)\n",
                    g_filterList[i]);
        }
    }
}
/* refresh */
/* r */
/* r2 */
/* r3 */
/* drv */
/* scn */
/* uart */
/* u1 */
/* u10 */
/* s1 */
/* s2 */
/* s2b */
/* s3 */
/* s4 */
/* s5 */
/* s6 */
/* s7 */
/* s7b */
/* s7c */
/* s7d */
/* s7e */
/* s7f */
/* s7g */
/* s7h */
/* s7i */
/* s7j */
/* s7k */
/* s7l */
/* s7m */
/* s7n */
/* s7o */
/* s7p */
/* s7q */
/* s7r */
/* s7s */
/* s7t */
/* s7u */
/* s7v */
/* s7w */
/* np */
/* umt */
