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

/*
 * 用例名称: ItPosixMutex091
 * 用例描述: 懒初始化失败回滚与资源恢复后重试
 *
 * 断言口径:
 *   耗尽内核 mux 池后分别用零初始化锁和 PTHREAD_MUTEX_INITIALIZER 锁首次加锁:
 *   - 均返回 EAGAIN
 *   - 零初始化锁保持 magic=0、handle=0，不发布 magic
 *   - PTHREAD_MUTEX_INITIALIZER 锁保持 magic/attrs 与 INVALID handle
 *   - 释放一个槽位后再次加锁可成功初始化并正常 unlock/destroy
 */

#include "It_posix_mutex.h"

static pthread_mutex_t g_mux091Zero;
static pthread_mutex_t g_mux091Init = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_mux091Pool[LOSCFG_BASE_IPC_MUX_LIMIT];

static UINT32 Testcase(VOID)
{
    pthread_mutex_t zeroMutex = {0};
    pthread_mutex_t initMutex = PTHREAD_MUTEX_INITIALIZER;
    UINT32 i;
    UINT32 created = 0;
    INT32 ret;

    /*
     * 用例可能在同一个镜像内被多轮重复执行：上一轮 destroy 后静态对象会残留
     * magic=0、handle=_MUX_INVALID_HANDLE，这里恢复本轮所需的初始状态。
     */
    g_mux091Zero = zeroMutex;
    g_mux091Init = initMutex;

    /* 1. 耗尽 mux 池 */
    for (i = 0; i < (UINT32)LOSCFG_BASE_IPC_MUX_LIMIT; i++) {
        ret = pthread_mutex_init(&g_mux091Pool[i], NULL);
        if (ret != 0) {
            break;
        }
        created++;
    }
    ICUNIT_GOTO_NOT_EQUAL(created, 0, created, EXIT);
    ICUNIT_GOTO_EQUAL(ret, EAGAIN, ret, EXIT);

    /* 2. 零初始化锁首次锁失败，不能留下 magic=MAGIC + handle=0 状态 */
    ret = pthread_mutex_lock(&g_mux091Zero);
    ICUNIT_GOTO_EQUAL(ret, EAGAIN, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_mux091Zero.magic, 0, g_mux091Zero.magic, EXIT);
    ICUNIT_GOTO_EQUAL(g_mux091Zero.handle, 0, g_mux091Zero.handle, EXIT);

    /* 3. PTHREAD_MUTEX_INITIALIZER 首次锁失败，保留原属性与 INVALID 句柄 */
    ret = pthread_mutex_lock(&g_mux091Init);
    ICUNIT_GOTO_EQUAL(ret, EAGAIN, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_mux091Init.magic, _MUX_MAGIC, g_mux091Init.magic, EXIT);
    ICUNIT_GOTO_EQUAL(g_mux091Init.handle, _MUX_INVALID_HANDLE, g_mux091Init.handle, EXIT);

    /* 4. 释放一个槽位后，零初始化锁可重试成功 */
    ret = pthread_mutex_destroy(&g_mux091Pool[created - 1]);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    created--;
    ret = pthread_mutex_lock(&g_mux091Zero);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_mux091Zero.magic, _MUX_MAGIC, g_mux091Zero.magic, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(g_mux091Zero.handle, _MUX_INVALID_HANDLE,
                          g_mux091Zero.handle, EXIT);
    ret = pthread_mutex_unlock(&g_mux091Zero);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_mutex_destroy(&g_mux091Zero);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* 5. 再释放一个槽位后，PTHREAD_MUTEX_INITIALIZER 锁可重试成功 */
    ICUNIT_GOTO_NOT_EQUAL(created, 0, created, EXIT);
    ret = pthread_mutex_destroy(&g_mux091Pool[created - 1]);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    created--;
    ret = pthread_mutex_lock(&g_mux091Init);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(g_mux091Init.magic, _MUX_MAGIC, g_mux091Init.magic, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(g_mux091Init.handle, _MUX_INVALID_HANDLE,
                          g_mux091Init.handle, EXIT);
    ret = pthread_mutex_unlock(&g_mux091Init);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_mutex_destroy(&g_mux091Init);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

EXIT:
    for (i = 0; i < created; i++) {
        (VOID)pthread_mutex_destroy(&g_mux091Pool[i]);
    }
    (VOID)pthread_mutex_unlock(&g_mux091Zero);
    (VOID)pthread_mutex_destroy(&g_mux091Zero);
    (VOID)pthread_mutex_unlock(&g_mux091Init);
    (VOID)pthread_mutex_destroy(&g_mux091Init);
    return LOS_OK;
}

VOID ItPosixMux091(VOID)
{
    TEST_ADD_CASE("ItPosixMux091", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
