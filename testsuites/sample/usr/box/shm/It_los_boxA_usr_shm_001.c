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

#define SHM_A001_SIZE      64U
#define SHM_A001_VALUE_A1  0x5A5AA001U
#define SHM_A001_VALUE_B   0xA5A5B001U
#define SHM_A001_VALUE_A2  0x5A5AA002U
#define SHM_A001_POLL_MAX  2000U
#define LOS_BOXB_ID_USR    1U

static BOOL ShmA001WaitStep(UINT32 step)
{
    UINT32 poll;

    for (poll = 0U; (poll < SHM_A001_POLL_MAX) && (g_utsShmStep < step); poll++) {
        (VOID)LOS_TaskDelay(1);
    }
    return (g_utsShmStep >= step) ? TRUE : FALSE;
}

/* COMMON_FLASH is nearly full: the prefix is stored once and each failure point passes a short message. */
static VOID ShmA001Fail(UINT32 *fails, const CHAR *msg)
{
    (*fails)++;
    dprintf("[BOXA] SHM-A-001: FAIL %s\n", msg);
}

static UINT32 TestCase(VOID)
{
    UINT32 fails = 0;
    UINT32 sid = 0U;
    UINT32 size = SHM_A001_SIZE;
    UINT32 ret;
    volatile UINT32 *shm = NULL;

    /* ---- create ---- */
    shm = (volatile UINT32 *)LOS_ShmCreate(&sid, &size);
    if ((shm == NULL) || (sid == 0U)) {
        ShmA001Fail(&fails, "ShmCreate returned NULL");
        ICUNIT_ASSERT_EQUAL(fails, 0, fails);
        return LOS_OK;
    }
    if ((size != SHM_A001_SIZE) || (*shm != 0U)) {
        dprintf("[BOXA] SHM-A-001: FAIL size %u, first word 0x%x (expected %u and 0)\n",
                size, *shm, SHM_A001_SIZE);
        fails++;
    }

    /* boxA maps its own region so that it can use it like boxB does */
    ret = LOS_ShmAttach(sid);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-001: FAIL owner ShmAttach ret=0x%x\n", ret);
        fails++;
    }

    *shm = SHM_A001_VALUE_A1;
    g_utsShmSid = sid;
    g_utsShmSize = size;
    g_utsShmStep = UTS_SHM_STEP_CREATED;

    /* ---- boxB confirms it is refused before the grant ---- */
    if (!ShmA001WaitStep(UTS_SHM_STEP_DENIED)) {
        ShmA001Fail(&fails, "boxB never answered");
        goto END;
    }

    /* ---- grant boxB and let it attach ---- */
    ret = LOS_SIdGrant(sid, LOS_BOXB_ID_USR);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-001: FAIL SIdGrant ret=0x%x\n", ret);
        fails++;
        goto END;
    }
    ret = LOS_ShmSetAccessFlag(sid, LOS_SHM_ACCESS_ATTACH);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-001: FAIL ShmSetAccessFlag ret=0x%x\n", ret);
        fails++;
        goto END;
    }
    g_utsShmStep = UTS_SHM_STEP_GRANTED;

    /* ---- boxB attaches, reads our value and writes its own ---- */
    if (!ShmA001WaitStep(UTS_SHM_STEP_B_WROTE)) {
        ShmA001Fail(&fails, "boxB never wrote");
        goto END;
    }
    if (g_utsShmBoxBAttachRet != LOS_OK) {
        dprintf("[BOXA] SHM-A-001: FAIL boxB ShmAttach ret=0x%x\n", g_utsShmBoxBAttachRet);
        fails++;
        goto END;
    }
    /* Zero copy: boxB's store must be visible to boxA through the region. */
    if (*shm != SHM_A001_VALUE_B) {
        dprintf("[BOXA] SHM-A-001: FAIL read 0x%x, expected boxB's 0x%x\n", *shm, SHM_A001_VALUE_B);
        fails++;
    }
    if (g_utsShmBoxBValue != SHM_A001_VALUE_B) {
        dprintf("[BOXA] SHM-A-001: FAIL boxB read back 0x%x\n", g_utsShmBoxBValue);
        fails++;
    }
    *shm = SHM_A001_VALUE_A2;
    g_utsShmStep = UTS_SHM_STEP_A_READ;

    /* ---- boxB reads the second value and detaches ---- */
    if (!ShmA001WaitStep(UTS_SHM_STEP_B_DONE)) {
        ShmA001Fail(&fails, "boxB never finished");
    }

END:
    /* Deliberately NOT deleted: the region stays mapped until the box exits. */
    /* The kernel destroys both boxes afterwards and checks the reclaim (acceptance case 3). */
    /* g_utsShmSid stays published so the coordinator can tell a reclaimed region from one that never existed. */
    ICUNIT_ASSERT_EQUAL(fails, 0, fails);
    return LOS_OK;
}

VOID ItLosBoxUsrShm001(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrShm001", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
