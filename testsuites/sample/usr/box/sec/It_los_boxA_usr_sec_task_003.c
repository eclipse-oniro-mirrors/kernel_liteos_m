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

/* ItLosBoxUsrSecTask003 - a box task may not operate on kernel tasks.
 *
 * Runs in boxA USER mode. Kernel task ids are plain small numbers; box task
 * ids carry the box number in bits 16..31. Every API addressed by task id
 * must refuse a kernel task to a box user task.
 *
 * Id 1 is a real kernel task. The check is proved with queries first - they
 * change nothing - and the calls that would modify the task follow only once
 * the queries say "not permitted". A regressed check therefore fails the
 * case without the case ever touching the kernel task. */

#include "osTest.h"
#include "syscalls.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root"
#endif

#define SEC_TASK003_KERNEL_TASK  1U

static UINT32 TestCase(VOID)
{
    TSK_INFO_S info;
    UINT32 status = 0;
    UINT16 prio;

    /* queries: refused with the permission error (the priority getter has no
     * error return and reports OS_INVALID instead) */
    ICUNIT_ASSERT_EQUAL(LOS_TaskInfoGet(SEC_TASK003_KERNEL_TASK, &info),
                        LOS_ERRNO_TSK_ID_PERM_ERR, LOS_ERRNO_TSK_ID_PERM_ERR);
    ICUNIT_ASSERT_EQUAL(LOS_TaskStatusGet(SEC_TASK003_KERNEL_TASK, &status),
                        LOS_ERRNO_TSK_ID_PERM_ERR, LOS_ERRNO_TSK_ID_PERM_ERR);
    prio = LOS_TaskPriGet(SEC_TASK003_KERNEL_TASK);
    ICUNIT_ASSERT_EQUAL(prio, (UINT16)OS_INVALID, prio);

    /* the queries were refused, so the owner check is in force: the calls
     * that would modify the task must be refused as well */
    ICUNIT_ASSERT_EQUAL(LOS_TaskResume(SEC_TASK003_KERNEL_TASK), LOS_ERRNO_TSK_ID_PERM_ERR, 0);
    ICUNIT_ASSERT_EQUAL(LOS_TaskSuspend(SEC_TASK003_KERNEL_TASK), LOS_ERRNO_TSK_ID_PERM_ERR, 0);
    ICUNIT_ASSERT_EQUAL(LOS_TaskPriSet(SEC_TASK003_KERNEL_TASK, 10), LOS_ERRNO_TSK_ID_PERM_ERR, 0);
    ICUNIT_ASSERT_EQUAL(LOS_TaskDelete(SEC_TASK003_KERNEL_TASK), LOS_ERRNO_TSK_ID_PERM_ERR, 0);

    return LOS_OK;
}

VOID ItLosBoxUsrSecTask003(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrSecTask003", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
