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
#include "uts_phase.h"

#ifdef LOS_ShmCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

#define SHM_A002_SIZE       64U
#define SHM_A002_BAD_ADDR   ((UINT32 *)0xFFFFFFF0U)

/* SHM-A-002: LOS_ShmCreate argument checks, live-SId refusal and control-block exhaustion. */
static UINT32 TestCase(VOID)
{
    UINT32 fails = 0;
    UINT32 sid = 0U;
    UINT32 ret;
    UINT32 size = SHM_A002_SIZE;
    UINT32 freeBlocks;
    UINT32 sids[LOSCFG_BASE_IPC_SHMEM_LIMIT] = {0};
    UINT32 idx;

    /* ---- zero size, and pointers outside the box data / stack ---- */
    size = 0U;
    if (LOS_ShmCreate(&sid, &size) != NULL) {
        dprintf("[BOXA] SHM-A-002: FAIL zero size accepted\n");
        fails++;
    }
    size = SHM_A002_SIZE;
    if (LOS_ShmCreate(&sid, NULL) != NULL) {
        dprintf("[BOXA] SHM-A-002: FAIL NULL size pointer accepted\n");
        fails++;
    }
    if (LOS_ShmCreate(&sid, SHM_A002_BAD_ADDR) != NULL) {
        dprintf("[BOXA] SHM-A-002: FAIL bad size pointer accepted\n");
        fails++;
    }
    if (LOS_ShmCreate(NULL, &size) != NULL) {
        dprintf("[BOXA] SHM-A-002: FAIL NULL sId pointer accepted\n");
        fails++;
    }
    if (LOS_ShmCreate(SHM_A002_BAD_ADDR, &size) != NULL) {
        dprintf("[BOXA] SHM-A-002: FAIL bad sId pointer accepted\n");
        fails++;
    }

    /* ---- a stale value in *sId is ignored and a new SId is generated ---- */
    sid = 0xFFFFFFFFU;
    size = SHM_A002_SIZE;
    if (LOS_ShmCreate(&sid, &size) == NULL) {
        dprintf("[BOXA] SHM-A-002: FAIL create with stale sId\n");
        ICUNIT_ASSERT_EQUAL(fails, 0, fails);
        return LOS_OK;
    }
    sids[0] = sid;

    /* ---- SHM-A-001 is still mapped by this task: a second attach is refused ---- */
    ret = LOS_ShmAttach(sid);
    if (ret != LOS_ERRNO_SHMEM_IN_USING) {
        dprintf("[BOXA] SHM-A-002: FAIL attach over a mapped region ret=0x%x\n", ret);
        fails++;
    }
    /* ---- the SId of a live region is refused; the region itself is untouched ---- */
    if (LOS_ShmGet(sid, &size) == NULL) {
        dprintf("[BOXA] SHM-A-002: FAIL ShmGet on the live region\n");
        fails++;
    }
    ret = sid;
    size = SHM_A002_SIZE * 2U;
    if (LOS_ShmCreate(&ret, &size) != NULL) {
        dprintf("[BOXA] SHM-A-002: FAIL create on the SId of a live region\n");
        fails++;
        (VOID)LOS_ShmDelete(ret);
    }
    if (LOS_ShmGet(sid, &size) == NULL) {
        dprintf("[BOXA] SHM-A-002: FAIL ShmGet after the refused create\n");
        fails++;
    } else if (size != SHM_A002_SIZE) {
        dprintf("[BOXA] SHM-A-002: FAIL live region resized to %u\n", size);
        fails++;
    }

    /* ---- SHM-A-001 leaves one region alive, so LIMIT-1 control blocks remain ---- */
    freeBlocks = LOSCFG_BASE_IPC_SHMEM_LIMIT - 1U;
    for (idx = 1U; idx < freeBlocks; idx++) {
        UINT32 sz = SHM_A002_SIZE;
        if (LOS_ShmCreate(&sids[idx], &sz) == NULL) {
            dprintf("[BOXA] SHM-A-002: FAIL create %u\n", idx);
            fails++;
            break;
        }
    }
    if (LOS_ShmCreate(&ret, &size) != NULL) {
        dprintf("[BOXA] SHM-A-002: FAIL create accepted with no control block left\n");
        fails++;
        (VOID)LOS_ShmDelete(ret);
    }

    for (idx = 0U; idx < freeBlocks; idx++) {
        if (sids[idx] != 0U) {
            (VOID)LOS_ShmDelete(sids[idx]);
        }
    }

    /* ---- the control blocks are back on the free list ---- */
    sid = 0U;
    size = SHM_A002_SIZE;
    if (LOS_ShmCreate(&sid, &size) == NULL) {
        dprintf("[BOXA] SHM-A-002: FAIL create after delete\n");
        fails++;
    } else {
        (VOID)LOS_ShmDelete(sid);
    }

    ICUNIT_ASSERT_EQUAL(fails, 0, fails);
    return LOS_OK;
}

VOID ItLosBoxUsrShm002(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrShm002", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
