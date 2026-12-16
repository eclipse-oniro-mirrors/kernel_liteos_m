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

#define SHM_B002_VALUE_B    0xA5A5B002U
#define SHM_B002_POLL_MAX   2000U
#define LOS_BOXA_ID_USR     0U
#define LOS_BOXB_ID_USR     1U

/* Bounded wait for the handshake to reach a step; yields so the peer runs. */
static BOOL ShmB002WaitStep(UINT32 step)
{
    UINT32 poll;

    for (poll = 0U; (poll < SHM_B002_POLL_MAX) && (g_utsShm2Step < step); poll++) {
        (VOID)LOS_TaskDelay(1);
    }
    return (g_utsShm2Step >= step) ? TRUE : FALSE;
}

static VOID ShmB002Fail(UINT32 *fails, const CHAR *msg)
{
    (*fails)++;
    dprintf("[BOXB] SHM-B-002: FAIL %s\n", msg);
}

/* SHM-B-002: boxB against a region owned by boxA - refused, granted, revoked. Pairs with SHM-A-004. */
static UINT32 TestCase(VOID)
{
    UINT32 fails = 0;
    UINT32 sid;
    UINT32 size = 0U;
    UINT32 ret;
    volatile UINT32 *shm = NULL;

    if (!ShmB002WaitStep(UTS_SHM2_STEP_CREATED) || (g_utsShm2Sid == 0U)) {
        ShmB002Fail(&fails, "boxA published no shared memory");
        g_utsShm2BoxBFails = fails;
        ICUNIT_ASSERT_EQUAL(fails, 0, fails);
        return LOS_OK;
    }
    sid = g_utsShm2Sid;

    /* ---- not granted: every access is refused, and boxB may not change the permissions ---- */
    if (LOS_SIdCheckGranted(sid) == LOS_OK) {
        ShmB002Fail(&fails, "SIdCheckGranted says granted before the grant");
    }
    if (LOS_ShmGet(sid, &size) != NULL) {
        ShmB002Fail(&fails, "ShmGet allowed before the grant");
    }
    if (LOS_ShmAttach(sid) == LOS_OK) {
        ShmB002Fail(&fails, "ShmAttach allowed before the grant");
        (VOID)LOS_ShmDetach();
    }
    if (LOS_ShmSetAccessFlag(sid, LOS_SHM_ACCESS_ATTACH) == LOS_OK) {
        ShmB002Fail(&fails, "ShmSetAccessFlag allowed for a non owner");
    }
    if (LOS_ShmDelete(sid) != LOS_ERRNO_SEC_PERM_DENIED) {
        ShmB002Fail(&fails, "ShmDelete of boxA's region NOT refused");
    }
    if (LOS_SIdDeGrant(sid, LOS_BOXB_ID_USR) != LOS_ERRNO_SEC_PERM_DENIED) {
        ShmB002Fail(&fails, "SIdDeGrant on boxA's region NOT refused");
    }
    if (LOS_SIdCheckBoxGranted(sid, LOS_BOXB_ID_USR) != LOS_ERRNO_SEC_PERM_DENIED) {
        ShmB002Fail(&fails, "SIdCheckBoxGranted on boxA's region NOT refused");
    }
    /* the owner box ID is refused before any ownership check */
    if (LOS_SIdGrant(sid, LOS_BOXA_ID_USR) != LOS_ERRNO_SEC_INVALID_BOXID) {
        ShmB002Fail(&fails, "SIdGrant to the owner box NOT refused");
    }
    g_utsShm2Step = UTS_SHM2_STEP_CHECKED;

    /* ---- granted and ATTACH: map the region and exchange a value ---- */
    if (!ShmB002WaitStep(UTS_SHM2_STEP_GRANTED)) {
        ShmB002Fail(&fails, "boxA never granted");
        g_utsShm2BoxBFails = fails;
        ICUNIT_ASSERT_EQUAL(fails, 0, fails);
        return LOS_OK;
    }
    if (LOS_SIdCheckGranted(sid) != LOS_OK) {
        ShmB002Fail(&fails, "SIdCheckGranted says not granted after the grant");
    }
    /* granted, but not the owner: the access flag was set by boxA and only boxA may change it */
    if (LOS_ShmSetAccessFlag(sid, LOS_SHM_ACCESS_DETACH) != LOS_ERRNO_SHMEM_INVALID_CALL) {
        ShmB002Fail(&fails, "ShmSetAccessFlag DETACH by a granted box NOT refused");
    }
    if (LOS_ShmSetAccessFlag(sid, LOS_SHM_ACCESS_ATTACH) != LOS_ERRNO_SHMEM_SAME_WITH_SET) {
        ShmB002Fail(&fails, "ShmSetAccessFlag ATTACH by a granted box NOT reported as same");
    }
    ret = LOS_ShmAttach(sid);
    if (ret != LOS_OK) {
        dprintf("[BOXB] SHM-B-002: FAIL ShmAttach ret=0x%x\n", ret);
        fails++;
    } else {
        shm = (volatile UINT32 *)LOS_ShmGet(sid, &size);
        if ((shm == NULL) || (size != g_utsShm2Size)) {
            dprintf("[BOXB] SHM-B-002: FAIL ShmGet %p size %u, boxA reported %u\n", (VOID *)shm, size, g_utsShm2Size);
            fails++;
        } else {
            if (*shm != 0U) {
                dprintf("[BOXB] SHM-B-002: FAIL fresh region holds 0x%x\n", *shm);
                fails++;
            }
            *shm = SHM_B002_VALUE_B;
            g_utsShm2Value = *shm;
        }
        /* a second attach of the same region by the same task is accepted */
        if (LOS_ShmAttach(sid) != LOS_OK) {
            ShmB002Fail(&fails, "second ShmAttach of the mapped region refused");
        }
        if (LOS_ShmDetach() != LOS_OK) {
            ShmB002Fail(&fails, "ShmDetach refused");
        }
        /* nothing is mapped now */
        if (LOS_ShmDetach() != LOS_ERRNO_SHMEM_INVALID_CALL) {
            ShmB002Fail(&fails, "ShmDetach without a mapping NOT refused");
        }
    }
    g_utsShm2Step = UTS_SHM2_STEP_USED;

    /* ---- revoked: the access is refused again although the region still exists ---- */
    if (!ShmB002WaitStep(UTS_SHM2_STEP_DEGRANTED)) {
        ShmB002Fail(&fails, "boxA never revoked the grant");
    } else {
        if (LOS_SIdCheckGranted(sid) == LOS_OK) {
            ShmB002Fail(&fails, "SIdCheckGranted says granted after the degrant");
        }
        if (LOS_ShmGet(sid, &size) != NULL) {
            ShmB002Fail(&fails, "ShmGet allowed after the degrant");
        }
    }
    g_utsShm2Step = UTS_SHM2_STEP_DENIED;

    g_utsShm2BoxBFails = fails;
    ICUNIT_ASSERT_EQUAL(fails, 0, fails);
    return LOS_OK;
}

VOID ItLosBoxBUsrShm002(VOID)
{
    TEST_ADD_CASE("ItLosBoxBUsrShm002", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
