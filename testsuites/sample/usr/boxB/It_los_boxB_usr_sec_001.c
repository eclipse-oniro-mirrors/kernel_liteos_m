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
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

/* ItLosBoxBUsrSec001 - a box task may not delete an IPC resource another
 * box owns.
 *
 * Runs in boxB USER mode. The handles below belong to resources that boxA
 * created (published through COMMON_RAM, see uts_phase.h). The boxes are
 * peers: boxB may hold the handle, but it must not be able to destroy the
 * resource. Every delete must be refused.
 *
 * This case runs first in boxB's suite, while boxA is parked waiting for
 * boxB: the resources exist for exactly that long. boxA releases them
 * afterwards and checks that they are all still there (g_utsBoxAResLost). */

#include "osTest.h"
#include "syscalls.h"
#include "los_mux.h"
#include "los_sem.h"
#include "los_queue.h"
#include "los_event.h"
#include "uts_phase.h"      /* g_utsBoxA*Sid: boxA-owned resources */

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

static UINT32 TestCase(VOID)
{
    UINT32 fails = 0;

    /* ---- mux ---- */
    if (g_utsBoxAMuxSid == 0U) {
        fails++;
        LOS_PrintStr("secB: boxA mux not published\n");
    } else if (LOS_MuxDelete(g_utsBoxAMuxSid) != LOS_ERRNO_MUX_INVALID) {
        fails++;
        LOS_PrintStr("secB: boxA mux delete NOT refused\n");
    }

    /* ---- semaphore ---- */
    if (g_utsBoxASemSid == 0U) {
        fails++;
        LOS_PrintStr("secB: boxA sem not published\n");
    } else if (LOS_SemDelete(g_utsBoxASemSid) != LOS_ERRNO_SEM_INVALID) {
        fails++;
        LOS_PrintStr("secB: boxA sem delete NOT refused\n");
    }

    /* ---- queue ---- */
    if (g_utsBoxAQueSid == 0U) {
        fails++;
        LOS_PrintStr("secB: boxA queue not published\n");
    } else if (LOS_QueueDelete(g_utsBoxAQueSid) != LOS_ERRNO_QUEUE_NOT_FOUND) {
        fails++;
        LOS_PrintStr("secB: boxA queue delete NOT refused\n");
    }

    /* ---- event ---- */
    if (g_utsBoxAEvtSid == 0U) {
        fails++;
        LOS_PrintStr("secB: boxA event not published\n");
    } else if (LOS_EventDelete(g_utsBoxAEvtSid) != LOS_ERRNO_SEC_PERM_DENIED) {
        fails++;
        LOS_PrintStr("secB: boxA event delete NOT refused\n");
    }

    /* tell boxA we are finished with its resources, whatever the outcome */
    g_utsBoxAResDone = 1U;

    ICUNIT_ASSERT_EQUAL(fails, 0, fails);
    return LOS_OK;
}

VOID ItLosBoxBUsrSec001(VOID)
{
    TEST_ADD_CASE("ItLosBoxBUsrSec001", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
