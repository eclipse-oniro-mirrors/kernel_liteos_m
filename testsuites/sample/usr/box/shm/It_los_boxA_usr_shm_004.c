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

#define SHM_A004_SIZE       64U
#define SHM_A004_VALUE_B    0xA5A5B002U
#define SHM_A004_POLL_MAX   2000U
#define SHM_A004_CHILD_STACK 1024U
#define SHM_A004_CHILD_PRIO  5U
#define SHM_A004_CHILD_TICKS 4U
#define LOS_BOXB_ID_USR     1U

static BOOL ShmA004WaitStep(UINT32 step)
{
    UINT32 poll;

    for (poll = 0U; (poll < SHM_A004_POLL_MAX) && (g_utsShm2Step < step); poll++) {
        (VOID)LOS_TaskDelay(1);
    }
    return (g_utsShm2Step >= step) ? TRUE : FALSE;
}

/* A child task of boxA maps the region and reports the word boxB wrote there. */
static volatile UINT32 g_shmA004ChildValue;
static volatile UINT32 g_shmA004ChildRet;

static UINT32 ShmA004ChildEntry(UINTPTR arg)
{
    UINT32 sid = (UINT32)arg;
    UINT32 size = 0U;
    volatile UINT32 *shm = NULL;

    g_shmA004ChildRet = (UINT32)LOS_ShmAttach(sid);
    if (g_shmA004ChildRet == LOS_OK) {
        shm = (volatile UINT32 *)LOS_ShmGet(sid, &size);
        g_shmA004ChildValue = (shm != NULL) ? *shm : 0U;
        (VOID)LOS_ShmDetach();
    }
    return 0U;
}

/* SHM-A-004: LOS_SIdGrant paths and the owner's view of a grant / revoke cycle. Pairs with SHM-B-002. */
static UINT32 TestCase(VOID)
{
    UINT32 fails = 0;
    UINT32 sid = 0U;
    UINT32 ret;
    UINT32 taskID = 0U;
    TSK_INIT_PARAM_S initParam = {0};
    UINT32 size = SHM_A004_SIZE;

    if (LOS_ShmCreate(&sid, &size) == NULL) {
        dprintf("[BOXA] SHM-A-004: FAIL create\n");
        ICUNIT_ASSERT_EQUAL(fails, 0, fails);
        return LOS_OK;
    }
    g_utsShm2Sid = sid;
    g_utsShm2Size = size;
    g_utsShm2Value = 0U;
    g_utsShm2BoxBFails = 0U;
    g_utsShm2Step = UTS_SHM2_STEP_CREATED;
    /* ---- LOS_SIdGrant argument checks (the region is ours) ---- */
    ret = LOS_SIdGrant(0U, LOS_BOXB_ID_USR);
    if (ret != LOS_ERRNO_SEC_INVALID_SID) {
        dprintf("[BOXA] SHM-A-004: FAIL grant SId 0 ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_SIdGrant(sid | 0x00F00000U, LOS_BOXB_ID_USR);
    if (ret != LOS_ERRNO_SEC_INVALID_SID) {
        dprintf("[BOXA] SHM-A-004: FAIL grant wrong type ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_SIdGrant(sid, LOSCFG_BASE_BOX_MAX_LIMIT);
    if (ret != LOS_ERRNO_SEC_INVALID_BOXID) {
        dprintf("[BOXA] SHM-A-004: FAIL grant to a box ID out of range ret=0x%x\n", ret);
        fails++;
    }
    ret = LOS_SIdGrant(sid, 0U);
    if (ret != LOS_ERRNO_SEC_INVALID_BOXID) {
        dprintf("[BOXA] SHM-A-004: FAIL grant to the owner box ret=0x%x\n", ret);
        fails++;
    }

    /* ---- boxB checks that it is refused ---- */
    if (!ShmA004WaitStep(UTS_SHM2_STEP_CHECKED)) {
        dprintf("[BOXA] SHM-A-004: FAIL boxB never answered\n");
        fails++;
        goto END;
    }

    /* ---- grant boxB and let it use the region ---- */
    ret = LOS_SIdGrant(sid, LOS_BOXB_ID_USR);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-004: FAIL grant ret=0x%x\n", ret);
        fails++;
        goto END;
    }
    if (LOS_SIdCheckBoxGranted(sid, LOS_BOXB_ID_USR) != LOS_OK) {
        dprintf("[BOXA] SHM-A-004: FAIL boxB not granted after the grant\n");
        fails++;
    }
    /* the owner always has access */
    if (LOS_SIdCheckGranted(sid) != LOS_OK) {
        dprintf("[BOXA] SHM-A-004: FAIL owner SIdCheckGranted refused\n");
        fails++;
    }
    ret = LOS_ShmSetAccessFlag(sid, LOS_SHM_ACCESS_ATTACH);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-004: FAIL set ATTACH ret=0x%x\n", ret);
        fails++;
        goto END;
    }
    g_utsShm2Step = UTS_SHM2_STEP_GRANTED;

    if (!ShmA004WaitStep(UTS_SHM2_STEP_USED)) {
        dprintf("[BOXA] SHM-A-004: FAIL boxB never finished\n");
        fails++;
        goto END;
    }
    fails += g_utsShm2BoxBFails;
    if (g_utsShm2Value != SHM_A004_VALUE_B) {
        dprintf("[BOXA] SHM-A-004: FAIL boxB read back 0x%x\n", g_utsShm2Value);
        fails++;
    }

    /* ---- a boxA child task reads boxB's word through its own mapping ---- */
    g_shmA004ChildValue = 0U;
    g_shmA004ChildRet = LOS_NOK;
    initParam.pfnTaskEntry = (TSK_ENTRY_FUNC)ShmA004ChildEntry;
    initParam.uwStackSize = SHM_A004_CHILD_STACK;
    initParam.pcName = "shmA004";
    initParam.usTaskPrio = SHM_A004_CHILD_PRIO;
    initParam.uwArg = (UINTPTR)sid;
    ret = LOS_TaskCreate(&taskID, &initParam);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-004: FAIL child create ret=0x%x\n", ret);
        fails++;
    } else {
        (VOID)LOS_TaskDelay(SHM_A004_CHILD_TICKS);
        if (g_shmA004ChildRet != LOS_OK) {
            dprintf("[BOXA] SHM-A-004: FAIL child attach ret=0x%x\n", g_shmA004ChildRet);
            fails++;
        } else if (g_shmA004ChildValue != SHM_A004_VALUE_B) {
            dprintf("[BOXA] SHM-A-004: FAIL child read 0x%x\n", g_shmA004ChildValue);
            fails++;
        }
    }

    /* ---- revoke: boxB loses the access at once ---- */
    ret = LOS_SIdDeGrant(sid, LOS_BOXB_ID_USR);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-004: FAIL degrant ret=0x%x\n", ret);
        fails++;
        goto END;
    }
    if (LOS_SIdCheckBoxGranted(sid, LOS_BOXB_ID_USR) != LOS_NOK) {
        dprintf("[BOXA] SHM-A-004: FAIL boxB still granted after the degrant\n");
        fails++;
    }
    ret = LOS_ShmSetAccessFlag(sid, LOS_SHM_ACCESS_DETACH);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-004: FAIL set DETACH ret=0x%x\n", ret);
        fails++;
        goto END;
    }
    g_utsShm2Step = UTS_SHM2_STEP_DEGRANTED;

    if (!ShmA004WaitStep(UTS_SHM2_STEP_DENIED)) {
        dprintf("[BOXA] SHM-A-004: FAIL boxB never confirmed the refused access\n");
        fails++;
    }

END:
    g_utsShm2Step = UTS_SHM2_STEP_DONE;
    ret = LOS_ShmDelete(sid);
    if (ret != LOS_OK) {
        dprintf("[BOXA] SHM-A-004: FAIL delete ret=0x%x\n", ret);
        fails++;
    }

    ICUNIT_ASSERT_EQUAL(fails, 0, fails);
    return LOS_OK;
}

VOID ItLosBoxUsrShm004(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrShm004", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
