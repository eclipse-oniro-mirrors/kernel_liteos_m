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

/* ItLosBoxUsrSecTask001 - task create user-address checks.
 *
 * Runs in boxA USER mode. Every pointer a box hands to the create API is
 * checked before the kernel uses it: the ID output must be writable, a
 * stack must lie entirely inside the box data window, and a name must be a
 * readable string with a terminator.
 *
 * Every create issued here must be refused, so the stack is never used and
 * a tiny array inside the box data window serves as the stack address. That
 * keeps this case from claiming box memory: boxA's heap has little slack
 * and a full-size static stack here would break the memory cases.
 * (That a refused create leaves no task behind is covered by
 * ItLosBoxUsr017, which goes on to create a task legally.) */

#include "osTest.h"
#include "syscalls.h"
#include "boxes_conf.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root"
#endif

/* A legal, aligned address inside the box data window; small on purpose -
 * no create in this case succeeds, so the stack is never used. The stack
 * SIZE passed to the kernel is the configured minimum, so that it is the
 * ADDRESS (not the size) the kernel refuses. */
static UINT64 g_secT1Stack[8] __attribute__((aligned(8)));
#define SEC_TASK001_STACK_SIZE  LOSCFG_BASE_CORE_TSK_MIN_STACK_SIZE

static VOID SecTask001Child(VOID)
{
}

static UINT32 TestCase(VOID)
{
    /* read-only storage: in flash, the box cannot write to it */
    static const UINT32 readOnlyId = 0;
    CHAR unterminatedName[LOS_TASK_NAMELEN] __attribute__((aligned(4))); /* aligned: word accesses on it must not trap on this target */
    UINT32 taskId = 0;
    UINT32 i;
    UINT32 ret;
    TSK_INIT_PARAM_S param = {0};

    param.pfnTaskEntry = (TSK_ENTRY_FUNC)SecTask001Child;
    param.uwStackSize = SEC_TASK001_STACK_SIZE;
    param.pcName = "SecTask001Child";
    param.usTaskPrio = 5;

    /* 1) the ID output is read-only.
     *    An invalid priority keeps the create from succeeding even if the
     *    address check regressed, so nothing is written to the read-only
     *    storage either way. */
    param.usTaskPrio = 0xFFFFU;
    ret = LOS_TaskCreateOnlyStatic((UINT32 *)(UINTPTR)&readOnlyId, &param, (VOID *)g_secT1Stack);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TSK_PTR_NULL, ret);
    param.usTaskPrio = 5;

    /* 2) an aligned stack top inside the box data window, but the stack
     *    runs past the end of it */
    ret = LOS_TaskCreateOnlyStatic(&taskId, &param, (VOID *)(BOXA_DATA_END - 8U));
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TSK_ID_INVALID, ret);

    /* 3) a name with no terminator within the task-name length.
     *    The name is checked before any other parameter. An entry function
     *    outside the box code window is passed as well: if the name check
     *    regressed, that is refused next, so no task can ever be created
     *    and run on the small stack above. The name must be what gets
     *    refused. */
    for (i = 0U; i < sizeof(unterminatedName); i++) {
        unterminatedName[i] = 'a';
    }
    param.pcName = unterminatedName;
    param.pfnTaskEntry = (TSK_ENTRY_FUNC)(UINTPTR)&readOnlyId;   /* in flash, not code */
    ret = LOS_TaskCreateOnlyStatic(&taskId, &param, (VOID *)g_secT1Stack);
    ICUNIT_ASSERT_EQUAL(ret, LOS_ERRNO_TSK_PTR_NULL, ret);
    ICUNIT_ASSERT_EQUAL(taskId, 0U, taskId);

    return LOS_OK;
}

VOID ItLosBoxUsrSecTask001(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrSecTask001", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
