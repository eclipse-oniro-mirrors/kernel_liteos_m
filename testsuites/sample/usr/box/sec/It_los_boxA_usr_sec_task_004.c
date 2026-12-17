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

/* ItLosBoxUsrSecTask004 - the kernel keeps its own copy of a task's name.
 *
 * Runs in boxA USER mode. A task name is handed to the kernel as a pointer
 * into the box's memory. The kernel copies it, so changing or releasing the
 * box's buffer after the create does not change what the kernel reports. */

#include "osTest.h"
#include "syscalls.h"

#ifdef LOS_TaskCreate
#error "usr test TU compiled under the kernel rename root"
#endif

static VOID SecTask004Child(VOID)
{
}

/* info.acName is not 4-byte aligned inside TSK_INFO_S and this target traps
 * unaligned word accesses, so strcmp / memcpy may not be used on it:
 * compare byte by byte. Returns LOS_OK when equal up to the terminator. */
static UINT32 SecTask004NameIs(const CHAR *name, const CHAR *expected)
{
    UINT32 i;

    for (i = 0U; i < LOS_TASK_NAMELEN; i++) {
        if (name[i] != expected[i]) {
            return LOS_NOK;
        }
        if (expected[i] == '\0') {
            return LOS_OK;
        }
    }
    return LOS_NOK;
}

static UINT32 TestCase(VOID)
{
    static const CHAR expectedName[] = "SecTask004";
    CHAR name[LOS_TASK_NAMELEN];
    UINT32 taskId = 0;
    UINT32 i;
    UINT32 ret;
    TSK_INFO_S info = {0};
    TSK_INIT_PARAM_S param = {0};

    /* filled byte by byte on purpose: a string initialiser would let the
     * compiler place the array on an odd address and copy it word by word,
     * and this target traps unaligned accesses */
    for (i = 0U; i < sizeof(expectedName); i++) {
        name[i] = expectedName[i];
    }

    param.pfnTaskEntry = (TSK_ENTRY_FUNC)SecTask004Child;
#ifdef LOSCFG_PLATFORM_HI3322
    param.uwStackSize = 0x800; /* 2048: FPU on, min-stack gate (see It_los_box_002.c) */
#else
    param.uwStackSize = 0x400;
#endif
    param.pcName = name;
    param.usTaskPrio = 5;

    ret = LOS_TaskCreateOnly(&taskId, &param);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* overwrite the buffer the name came from: every byte, no terminator */
    (VOID)memset_s(name, sizeof(name), 'X', sizeof(name));

    ret = LOS_TaskInfoGet(taskId, &info);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    /* byte-wise read: info.acName is not aligned for word accesses */
    ret = SecTask004NameIs(info.acName, "SecTask004");
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_TaskDelete(taskId);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    LOS_TaskStackRecycle();
    return LOS_OK;
}

VOID ItLosBoxUsrSecTask004(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrSecTask004", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
