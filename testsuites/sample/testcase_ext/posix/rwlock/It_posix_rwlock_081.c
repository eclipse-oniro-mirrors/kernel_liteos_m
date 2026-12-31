/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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


#include "It_posix_rwlock.h"

static pthread_rwlock_t g_rwl081;

/* Summary: pthread_rwlock_init/pthread_rwlock_rdlock; expects OK, tid < LOSCFG_BASE_CORE_TSK_L. */
static UINT32 Testcase(VOID)
{
    LosTaskCB *neighbor = NULL;
    UINT32 tid;
    UINTPTR intSave;
    UINTPTR spBefore;
    UINTPTR spHold;
    INT32 ret;

    ret = pthread_rwlock_init(&g_rwl081, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    tid = LOS_CurTaskIDGet();
    ICUNIT_ASSERT_EQUAL(tid < LOSCFG_BASE_CORE_TSK_LIMIT, TRUE, tid);

    neighbor = (LosTaskCB *)((CHAR *)OS_TCB_FROM_TID(tid) + sizeof(LosTaskCB));

    intSave = LOS_IntLock();
    spBefore = (UINTPTR)neighbor->stackPointer;
    ret = pthread_rwlock_rdlock(&g_rwl081);
    spHold = (UINTPTR)neighbor->stackPointer;
    LOS_IntRestore(intSave);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(spHold, spBefore, spHold);

    ret = pthread_rwlock_unlock(&g_rwl081);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    intSave = LOS_IntLock();
    spBefore = (UINTPTR)neighbor->stackPointer;
    ret = pthread_rwlock_wrlock(&g_rwl081);
    spHold = (UINTPTR)neighbor->stackPointer;
    LOS_IntRestore(intSave);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ICUNIT_ASSERT_EQUAL(spHold, spBefore, spHold);

    ret = pthread_rwlock_unlock(&g_rwl081);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = pthread_rwlock_destroy(&g_rwl081);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return LOS_OK;
}

VOID ItPosixRwlock081(VOID)
{
    TEST_ADD_CASE("ItPosixRwlock081", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
