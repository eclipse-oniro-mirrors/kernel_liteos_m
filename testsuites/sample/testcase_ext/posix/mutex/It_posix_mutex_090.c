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
 * 用例名称: ItPosixMutex090
 * 用例描述: 零初始化静态锁多任务并发懒初始化与互斥保护
 *
 * 断言口径:
 *   两个任务同时首次访问一组 .bss 中的 pthread_mutex_t:
 *   - 所有 lock/unlock 成功，共享计数严格等于任务数 * 轮数
 *   - 每个锁初始化后 magic/handle 有效
 *   - 懒初始化消耗的 mux 槽位恰好等于锁数量，无重复创建泄漏
 *   - destroy 后槽位全部回收
 */

#include "It_posix_mutex.h"

#define MUX090_TASK_NUM  2
#define MUX090_LOOP_NUM  4
#define MUX090_ROUNDS    8
#define MUX090_MUX_INDEX_MASK 0xFFFFu

static pthread_mutex_t g_mux090Mutex[MUX090_LOOP_NUM];
static pthread_mutex_t g_mux090Pool[LOSCFG_BASE_IPC_MUX_LIMIT];
static volatile UINT32 g_mux090Start;
static volatile UINT32 g_mux090Done;
static volatile UINT32 g_mux090Error;
static volatile UINT32 g_mux090Counter[MUX090_LOOP_NUM];

static UINT32 CountFreeMux090(VOID)
{
    UINT32 i;
    UINT32 count = 0;

    for (i = 0; i < (UINT32)LOSCFG_BASE_IPC_MUX_LIMIT; i++) {
        if (pthread_mutex_init(&g_mux090Pool[i], NULL) != 0) {
            break;
        }
        count++;
    }
    for (i = 0; i < count; i++) {
        (VOID)pthread_mutex_destroy(&g_mux090Pool[i]);
    }
    return count;
}

static VOID *Task090(VOID *arg)
{
    UINT32 id = (UINT32)(UINTPTR)arg;
    UINT32 i;
    UINT32 round;
    INT32 ret;

    while (g_mux090Start == 0) {
        LOS_TaskDelay(1);
    }

    for (round = 0; round < MUX090_ROUNDS; round++) {
        for (i = 0; i < MUX090_LOOP_NUM; i++) {
            ret = pthread_mutex_lock(&g_mux090Mutex[i]);
            if (ret != 0) {
                g_mux090Error = ((id + 1U) << 16) | (UINT32)ret;
                g_mux090Done++;
                return NULL;
            }
            g_mux090Counter[i]++;
            if ((round & 1U) != 0) {
                (VOID)sched_yield();
            }
            ret = pthread_mutex_unlock(&g_mux090Mutex[i]);
            if (ret != 0) {
                g_mux090Error = ((id + 1U) << 16) | (UINT32)ret;
                g_mux090Done++;
                return NULL;
            }
        }
        (VOID)sched_yield();
    }

    g_mux090Done++;
    return NULL;
}

static UINT32 Testcase(VOID)
{
    pthread_t th[MUX090_TASK_NUM];
    pthread_attr_t attr[MUX090_TASK_NUM];
    UINT32 attrCount = 0;
    UINT32 createdThreads = 0;
    UINT32 joinedThreads = 0;
    UINT32 freeBefore;
    UINT32 freeAfter;
    UINT32 i;
    UINT32 ret;

    g_mux090Start = 0;
    g_mux090Done = 0;
    g_mux090Error = 0;
    for (i = 0; i < MUX090_LOOP_NUM; i++) {
        g_mux090Counter[i] = 0;
    }

    freeBefore = CountFreeMux090();
    ICUNIT_GOTO_NOT_EQUAL(freeBefore, 0, freeBefore, EXIT);
    ICUNIT_GOTO_EQUAL(freeBefore > MUX090_LOOP_NUM, TRUE, freeBefore, EXIT);

    for (i = 0; i < MUX090_TASK_NUM; i++) {
        ret = PosixPthreadInit(&attr[i], MUTEX_TEST_LOW_PRIO);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        attrCount++;
        ret = pthread_create(&th[i], &attr[i], Task090, (VOID *)(UINTPTR)i);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
        createdThreads++;
    }

    g_mux090Start = 1;
    for (i = 0; (i < 200) && (g_mux090Done < MUX090_TASK_NUM); i++) {
        LOS_TaskDelay(1);
    }
    ICUNIT_GOTO_EQUAL(g_mux090Done, MUX090_TASK_NUM, g_mux090Done, EXIT);

    for (i = 0; i < createdThreads; i++) {
        ret = PosixPthreadDestroy(&attr[i], th[i]);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        joinedThreads++;
    }

    ICUNIT_GOTO_EQUAL(g_mux090Error, 0, g_mux090Error, EXIT);
    for (i = 0; i < MUX090_LOOP_NUM; i++) {
        ICUNIT_GOTO_EQUAL(g_mux090Counter[i], MUX090_TASK_NUM * MUX090_ROUNDS,
                          g_mux090Counter[i], EXIT);
        ICUNIT_GOTO_EQUAL(g_mux090Mutex[i].magic, _MUX_MAGIC, g_mux090Mutex[i].magic, EXIT);
        ICUNIT_GOTO_NOT_EQUAL(g_mux090Mutex[i].handle, _MUX_INVALID_HANDLE,
                              g_mux090Mutex[i].handle, EXIT);
        ICUNIT_GOTO_EQUAL((g_mux090Mutex[i].handle & MUX090_MUX_INDEX_MASK) <
                          (UINT32)LOSCFG_BASE_IPC_MUX_LIMIT,
                          TRUE, g_mux090Mutex[i].handle, EXIT);
    }

    freeAfter = CountFreeMux090();
    ICUNIT_GOTO_EQUAL(freeAfter, freeBefore - MUX090_LOOP_NUM, freeAfter, EXIT);

    for (i = 0; i < MUX090_LOOP_NUM; i++) {
        ret = pthread_mutex_destroy(&g_mux090Mutex[i]);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
        ICUNIT_GOTO_EQUAL(g_mux090Mutex[i].magic, 0, g_mux090Mutex[i].magic, EXIT);
        ICUNIT_GOTO_EQUAL(g_mux090Mutex[i].handle, _MUX_INVALID_HANDLE,
                          g_mux090Mutex[i].handle, EXIT);
    }

    freeAfter = CountFreeMux090();
    ICUNIT_GOTO_EQUAL(freeAfter, freeBefore, freeAfter, EXIT);

    return LOS_OK;

EXIT:
    g_mux090Start = 1;
    for (i = joinedThreads; i < createdThreads; i++) {
        (VOID)PosixPthreadDestroy(&attr[i], th[i]);
    }
    for (i = createdThreads; i < attrCount; i++) {
        (VOID)pthread_attr_destroy(&attr[i]);
    }
    for (i = 0; i < MUX090_LOOP_NUM; i++) {
        (VOID)pthread_mutex_unlock(&g_mux090Mutex[i]);
        (VOID)pthread_mutex_destroy(&g_mux090Mutex[i]);
    }
    return LOS_OK;
}

VOID ItPosixMux090(VOID)
{
    TEST_ADD_CASE("ItPosixMux090", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
