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


#include "It_posix_mutex.h"

static pthread_mutex_t g_mux092;

/* Summary: pthread_mutex_lock/pthread_mutex_destroy; expects OK/EBUSY, g_mux092.magic=_MUX_MAGIC. */
static UINT32 Testcase(VOID)
{
    UINT32 oldHandle;
    INT32 ret;

    ret = pthread_mutex_lock(&g_mux092);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_mux092.magic, _MUX_MAGIC, g_mux092.magic, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(g_mux092.handle, _MUX_INVALID_HANDLE, g_mux092.handle, EXIT);
    oldHandle = g_mux092.handle;

    ret = pthread_mutex_destroy(&g_mux092);
    ICUNIT_GOTO_EQUAL(ret, EBUSY, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_mux092.magic, _MUX_MAGIC, g_mux092.magic, EXIT);
    ICUNIT_GOTO_EQUAL(g_mux092.handle, oldHandle, g_mux092.handle, EXIT);

    ret = pthread_mutex_unlock(&g_mux092);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = pthread_mutex_destroy(&g_mux092);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_mux092.magic, 0, g_mux092.magic, EXIT);
    ICUNIT_GOTO_EQUAL(g_mux092.handle, _MUX_INVALID_HANDLE, g_mux092.handle, EXIT);

    ret = pthread_mutex_lock(&g_mux092);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_mux092.magic, _MUX_MAGIC, g_mux092.magic, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(g_mux092.handle, _MUX_INVALID_HANDLE, g_mux092.handle, EXIT);
    ret = pthread_mutex_unlock(&g_mux092);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_mutex_destroy(&g_mux092);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    return LOS_OK;

EXIT:
    (VOID)pthread_mutex_unlock(&g_mux092);
    (VOID)pthread_mutex_destroy(&g_mux092);
    return LOS_OK;
}

VOID ItPosixMux092(VOID)
{
    TEST_ADD_CASE("ItPosixMux092", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
