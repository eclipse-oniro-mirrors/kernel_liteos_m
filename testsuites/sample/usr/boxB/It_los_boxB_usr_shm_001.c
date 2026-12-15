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

#include "osTest.h"
#include "syscalls.h"
#include "los_shmem.h"
#include "los_perm.h"
#include "uts_phase.h"

#ifdef LOS_ShmCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

#define SHM_B001_VALUE_A1  0x5A5AA001U   /* first value written by boxA */
#define SHM_B001_VALUE_B   0xA5A5B001U   /* value written by boxB */
#define SHM_B001_VALUE_A2  0x5A5AA002U   /* second value written by boxA */
#define SHM_B001_POLL_MAX  2000U

/* Bounded wait for the handshake to reach a step; yields so the peer runs. */
static BOOL ShmB001WaitStep(UINT32 step)
{
    UINT32 poll;

    for (poll = 0U; (poll < SHM_B001_POLL_MAX) && (g_utsShmStep < step); poll++) {
        (VOID)LOS_TaskDelay(1);
    }
    return (g_utsShmStep >= step) ? TRUE : FALSE;
}

/* COMMON_FLASH is nearly full: the prefix is stored once and each failure point passes a short message. */
static VOID ShmB001Fail(UINT32 *fails, const CHAR *msg)
{
    (*fails)++;
    dprintf("[BOXB] SHM-B-001: FAIL %s\n", msg);
}

static UINT32 TestCase(VOID)
{
    UINT32 fails = 0;
    UINT32 size = 0U;
    UINT32 ret;
    volatile UINT32 *shm = NULL;

    /* ---- boxA must have created the region first ---- */
    if (!ShmB001WaitStep(UTS_SHM_STEP_CREATED) || (g_utsShmSid == 0U)) {
        ShmB001Fail(&fails, "boxA published no shared memory");
        ICUNIT_ASSERT_EQUAL(fails, 0, fails);
        return LOS_OK;
    }

    /* ---- before the grant an unauthorised box must be refused ---- */
    if (LOS_ShmGet(g_utsShmSid, &size) != NULL) {
        ShmB001Fail(&fails, "ShmGet allowed before the grant");
    }
    if (LOS_SIdCheckGranted(g_utsShmSid) == LOS_OK) {
        ShmB001Fail(&fails, "SIdCheckGranted says granted before the grant");
    }
    if (LOS_ShmAttach(g_utsShmSid) == LOS_OK) {
        /* must not happen: the grant check sits in front of the attach */
        ShmB001Fail(&fails, "ShmAttach allowed before the grant");
        (VOID)LOS_ShmDetach();
    }
    g_utsShmStep = UTS_SHM_STEP_DENIED;

    /* ---- after the grant: attach and map the region ---- */
    if (!ShmB001WaitStep(UTS_SHM_STEP_GRANTED)) {
        ShmB001Fail(&fails, "boxA never granted");
        ICUNIT_ASSERT_EQUAL(fails, 0, fails);
        return LOS_OK;
    }
    ret = LOS_ShmAttach(g_utsShmSid);
    g_utsShmBoxBAttachRet = ret;
    if (ret != LOS_OK) {
        dprintf("[BOXB] SHM-B-001: FAIL ShmAttach ret=0x%x\n", ret);
        fails++;
        g_utsShmStep = UTS_SHM_STEP_B_DONE;
        ICUNIT_ASSERT_EQUAL(fails, 0, fails);
        return LOS_OK;
    }
    shm = (volatile UINT32 *)LOS_ShmGet(g_utsShmSid, &size);
    if (shm == NULL) {
        ShmB001Fail(&fails, "ShmGet after attach returned NULL");
        goto OUT;
    }
    if (size != g_utsShmSize) {
        dprintf("[BOXB] SHM-B-001: FAIL size %u, boxA reported %u\n", size, g_utsShmSize);
        fails++;
    }

    /* ---- read what boxA wrote, write our own value ---- */
    /* The MPU region opened by LOS_ShmAttach is the only thing making boxA's heap writable from here. */
    if (*shm != SHM_B001_VALUE_A1) {
        dprintf("[BOXB] SHM-B-001: FAIL read 0x%x, expected boxA's 0x%x\n", *shm, SHM_B001_VALUE_A1);
        fails++;
    }
    *shm = SHM_B001_VALUE_B;
    g_utsShmBoxBValue = *shm;       /* report what is really in the region */
    g_utsShmStep = UTS_SHM_STEP_B_WROTE;

    /* ---- read the second value boxA writes ---- */
    if (!ShmB001WaitStep(UTS_SHM_STEP_A_READ)) {
        ShmB001Fail(&fails, "boxA never wrote its second value");
    } else if (*shm != SHM_B001_VALUE_A2) {
        dprintf("[BOXB] SHM-B-001: FAIL second read 0x%x, expected 0x%x\n", *shm, SHM_B001_VALUE_A2);
        fails++;
    }

OUT:
    (VOID)LOS_ShmDetach();
    g_utsShmStep = UTS_SHM_STEP_B_DONE;
    ICUNIT_ASSERT_EQUAL(fails, 0, fails);
    return LOS_OK;
}

VOID ItLosBoxBUsrShm001(VOID)
{
    TEST_ADD_CASE("ItLosBoxBUsrShm001", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
