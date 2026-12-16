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

#define SHM_A003_SIZE       64U
#define SHM_A003_BAD_BOX    64U
#define LOS_BOXB_ID_USR     1U

/* SHM-A-003: LOS_ShmSetAccessFlag, LOS_ShmDelete, LOS_SIdDeGrant and LOS_SIdCheckBoxGranted paths. */
static UINT32 TestCase(VOID)
{
    UINT32 fails = 0;
    UINT32 sid = 0U;
    UINT32 ghostSid;
    UINT32 ret;
    UINT32 size = SHM_A003_SIZE;

    if (LOS_ShmCreate(&sid, &size) == NULL) {
        dprintf("[BOXA] SHM-A-003: FAIL create\n");
        ICUNIT_ASSERT_EQUAL(fails, 0, fails);
        return LOS_OK;
    }

    /* ---- LOS_ShmSetAccessFlag ---- */
    ret = LOS_ShmSetAccessFlag(sid, 0U);
    if (ret != LOS_ERRNO_SHMEM_INVALID_PARAM) {
        dprintf("[BOXA] SHM-A-003: FAIL flag 0 ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_ShmSetAccessFlag(0U, LOS_SHM_ACCESS_ATTACH);
    if (ret != LOS_ERRNO_SEC_INVALID_SID) {
        dprintf("[BOXA] SHM-A-003: FAIL flag on SId 0 ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_ShmSetAccessFlag(sid, LOS_SHM_ACCESS_ATTACH);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-003: FAIL set ATTACH ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_ShmSetAccessFlag(sid, LOS_SHM_ACCESS_ATTACH);
    if (ret != LOS_ERRNO_SHMEM_SAME_WITH_SET) {
        dprintf("[BOXA] SHM-A-003: FAIL set ATTACH twice ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_ShmSetAccessFlag(sid, LOS_SHM_ACCESS_DETACH);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-003: FAIL set DETACH ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_ShmSetAccessFlag(sid, LOS_SHM_ACCESS_DETACH);
    if (ret != LOS_ERRNO_SHMEM_SAME_WITH_SET) {
        dprintf("[BOXA] SHM-A-003: FAIL set DETACH twice ret=0x%x\n", ret);
        fails++;
    }

    /* ---- LOS_SIdCheckBoxGranted / LOS_SIdGrant / LOS_SIdDeGrant ---- */
    ret = LOS_SIdCheckBoxGranted(sid, LOS_BOXB_ID_USR);
    if (ret != LOS_NOK) {
        dprintf("[BOXA] SHM-A-003: FAIL boxB granted on a fresh region ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_SIdGrant(sid, LOS_BOXB_ID_USR);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-003: FAIL grant ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_SIdCheckBoxGranted(sid, LOS_BOXB_ID_USR);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-003: FAIL boxB not granted after the grant ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_SIdDeGrant(sid, LOS_BOXB_ID_USR);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-003: FAIL degrant ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_SIdCheckBoxGranted(sid, LOS_BOXB_ID_USR);
    if (ret != LOS_NOK) {
        dprintf("[BOXA] SHM-A-003: FAIL boxB still granted after the degrant ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_SIdCheckBoxGranted(0U, LOS_BOXB_ID_USR);
    if (ret != LOS_ERRNO_SEC_INVALID_SID) {
        dprintf("[BOXA] SHM-A-003: FAIL CheckBoxGranted SId 0 ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_SIdCheckBoxGranted(sid, SHM_A003_BAD_BOX);
    if (ret != LOS_ERRNO_SEC_INVALID_BOXID) {
        dprintf("[BOXA] SHM-A-003: FAIL CheckBoxGranted bad box ret=0x%x\n", ret);
        fails++;
    }

    /* ---- LOS_ShmDelete ---- */
    ret = LOS_ShmDelete(0U);
    if (ret != LOS_ERRNO_SEC_INVALID_SID) {
        dprintf("[BOXA] SHM-A-003: FAIL delete SId 0 ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_ShmDelete(sid | 0x00F00000U);
    if (ret != LOS_ERRNO_SEC_INVALID_SID) {
        dprintf("[BOXA] SHM-A-003: FAIL delete wrong type ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_ShmSetAccessFlag(sid, LOS_SHM_ACCESS_ATTACH);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-003: FAIL re-set ATTACH ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_ShmDelete(sid);
    if (ret != LOS_ERRNO_SHMEM_IN_USING) {
        dprintf("[BOXA] SHM-A-003: FAIL delete while ATTACH ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_ShmSetAccessFlag(sid, LOS_SHM_ACCESS_DETACH);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-003: FAIL set DETACH before delete ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_ShmDelete(sid);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-003: FAIL delete ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_ShmDelete(sid);
    if (ret != LOS_ERRNO_SEC_INVALID_SID) {
        dprintf("[BOXA] SHM-A-003: FAIL delete twice ret=0x%x\n", ret);
        fails++;
    }

    /* ---- DETACH on a fresh region: the flag starts as UNINIT, so no box owns it yet ---- */
    if (LOS_ShmCreate(&sid, &size) == NULL) {
        dprintf("[BOXA] SHM-A-003: FAIL create for the UNINIT check\n");
        fails++;
    } else {
        ret = LOS_ShmSetAccessFlag(sid, LOS_SHM_ACCESS_DETACH);
        if (ret != LOS_OK) {
            dprintf("[BOXA] SHM-A-003: FAIL set DETACH on a fresh region ret=0x%x\n", ret);
            fails++;
        }
        (VOID)LOS_ShmDelete(sid);
    }

    /* ---- a well formed SId that names no object: every API reports an invalid SId ---- */
    /* sId layout: bit31 | boxId<<24 | type<<20 | pool index<<10 | salt. Point the pool index
     * (bits 10..19) at a slot no live object uses; the SID pool holds far fewer than 1024 slots. */
    ghostSid = (sid & ~(0x000FFC00U)) | (0x3FFU << 10);
    if (LOS_ShmGet(ghostSid, &size) != NULL) {
        dprintf("[BOXA] SHM-A-003: FAIL ShmGet on a free SId\n");
        fails++;
    }
    if (LOS_ShmDelete(ghostSid) != LOS_ERRNO_SEC_INVALID_SID) {
        dprintf("[BOXA] SHM-A-003: FAIL ShmDelete on a free SId ret=0x%x\n", LOS_ShmDelete(ghostSid));
        fails++;
    }
    if (LOS_SIdGrant(ghostSid, LOS_BOXB_ID_USR) != LOS_ERRNO_SEC_INVALID_SID) {
        dprintf("[BOXA] SHM-A-003: FAIL SIdGrant on a free SId\n");
        fails++;
    }
    if (LOS_SIdCheckGranted(ghostSid) != LOS_ERRNO_SEC_INVALID_SID) {
        dprintf("[BOXA] SHM-A-003: FAIL SIdCheckGranted on a free SId\n");
        fails++;
    }
    if (LOS_SIdCheckBoxGranted(ghostSid, LOS_BOXB_ID_USR) != LOS_ERRNO_SEC_INVALID_SID) {
        dprintf("[BOXA] SHM-A-003: FAIL SIdCheckBoxGranted on a free SId\n");
        fails++;
    }

    ICUNIT_ASSERT_EQUAL(fails, 0, fails);
    return LOS_OK;
}

VOID ItLosBoxUsrShm003(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrShm003", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
