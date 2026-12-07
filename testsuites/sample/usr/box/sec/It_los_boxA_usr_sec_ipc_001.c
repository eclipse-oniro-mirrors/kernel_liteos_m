/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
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
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

/* ItLosBoxUsrSecIpc001 - a box task may not delete an IPC resource it does
 * not own.
 *
 * Runs in boxA USER mode. The handles below belong to resources the KERNEL
 * created before the box suites started (published through COMMON_RAM, see
 * uts_phase.h). A box may use such a resource but must not destroy it: each
 * delete must be refused, and the resource must still work afterwards.
 *
 * Scope: this proves the "kernel-owned resource" side. "One box may not
 * delete another box's resource" is checked by the same code in the delete
 * paths, but a box cannot obtain a real resource of another box here (the
 * other box has already been destroyed by the fault injection when this case
 * runs), so that side is not covered by this case. */

#include "osTest.h"
#include "syscalls.h"
#include "los_mux.h"
#include "los_sem.h"
#include "los_queue.h"
#include "los_event.h"
#include "uts_phase.h"      /* g_utsKernel*Sid: kernel-owned resources */

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

/* event bit used only here: outside the range the event API reserves for
 * error codes, and used by nobody else */
#define SEC_IPC001_EVT_BIT  0x80000000U

static UINT32 TestCase(VOID)
{
    UINT32 fails = 0;
    UINT32 val;

    /* ---- mux: delete refused, lock / unlock still work ---- */
    if (g_utsKernelMuxSid == 0U) {
        fails++;
        LOS_PrintStr("sec ipc: kernel mux not published\n");
    } else {
        if (LOS_MuxDelete(g_utsKernelMuxSid) != LOS_ERRNO_MUX_INVALID) {
            fails++;
            LOS_PrintStr("sec ipc: kernel mux delete NOT refused\n");
        }
        if ((LOS_MuxPend(g_utsKernelMuxSid, LOS_NO_WAIT) != LOS_OK) ||
            (LOS_MuxPost(g_utsKernelMuxSid) != LOS_OK)) {
            fails++;
            LOS_PrintStr("sec ipc: kernel mux unusable after refused delete\n");
        }
    }

    /* ---- semaphore: delete refused, value still readable ---- */
    if (g_utsKernelSemSid == 0U) {
        fails++;
        LOS_PrintStr("sec ipc: kernel sem not published\n");
    } else {
        INT32 semVal = -1;

        if (LOS_SemDelete(g_utsKernelSemSid) != LOS_ERRNO_SEM_INVALID) {
            fails++;
            LOS_PrintStr("sec ipc: kernel sem delete NOT refused\n");
        }
        if (LOS_SemGetValue(g_utsKernelSemSid, &semVal) != LOS_OK) {
            fails++;
            LOS_PrintStr("sec ipc: kernel sem unusable after refused delete\n");
        }
    }

    /* ---- queue: delete refused, info still readable ---- */
    if (g_utsKernelQueSid == 0U) {
        fails++;
        LOS_PrintStr("sec ipc: kernel queue not published\n");
    } else {
        QUEUE_INFO_S queInfo;

        if (LOS_QueueDelete(g_utsKernelQueSid) != LOS_ERRNO_QUEUE_NOT_FOUND) {
            fails++;
            LOS_PrintStr("sec ipc: kernel queue delete NOT refused\n");
        }
        if (LOS_QueueInfoGet(g_utsKernelQueSid, &queInfo) != LOS_OK) {
            fails++;
            LOS_PrintStr("sec ipc: kernel queue unusable after refused delete\n");
        }
    }

    /* ---- event: delete refused, still writable and readable ----
     * Read-and-clear, so nothing is left behind on the kernel's event. */
    if (g_utsKernelEvtSid == 0U) {
        fails++;
        LOS_PrintStr("sec ipc: kernel event not published\n");
    } else {
        if (LOS_EventDelete(g_utsKernelEvtSid) != LOS_ERRNO_SEC_PERM_DENIED) {
            fails++;
            LOS_PrintStr("sec ipc: kernel event delete NOT refused\n");
        }
        if (LOS_EventWriteWithSId(g_utsKernelEvtSid, SEC_IPC001_EVT_BIT) != LOS_OK) {
            fails++;
            LOS_PrintStr("sec ipc: kernel event unusable after refused delete\n");
        } else {
            val = LOS_EventPollWithSId(g_utsKernelEvtSid, SEC_IPC001_EVT_BIT,
                                       LOS_WAITMODE_OR | LOS_WAITMODE_CLR);
            if (val != SEC_IPC001_EVT_BIT) {
                fails++;
                LOS_PrintStr("sec ipc: kernel event read back FAIL\n");
            }
        }
    }

    /* ---- the other direction: boxB was given the handles of resources
     * this box created and must not have been able to delete them. This box
     * released them again before this suite started; every release that
     * failed means boxB destroyed one. (The handles themselves are gone by
     * now, so the count is what is checked here.) */
    if (g_utsBoxAResLost != 0U) {
        fails++;
        LOS_PrintStr("sec ipc: resources of this box were deleted from boxB\n");
    }

    ICUNIT_ASSERT_EQUAL(fails, 0, fails);
    return LOS_OK;
}

VOID ItLosBoxUsrSecIpc001(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrSecIpc001", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
