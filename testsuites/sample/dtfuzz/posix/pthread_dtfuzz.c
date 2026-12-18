/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to
 *    endorse or promote products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * posix/pthread_dtfuzz.c -- POSIX 线程 3 目标（1:1 移植 sample/fuzz/posix/pthread 基线）。
 * cleanup_push/pop 只在子线程内调用（非 pthread 任务调用是缺陷 S13/问题39，
 * 探针留旧套件隔离）。cancel 路径经子线程 + join 回收。
 */

/* _GNU_SOURCE 须先于一切系统头（pthread_np 族门控，同旧套件惯例） */
/* POSIX 目标依赖 musl+POSIX 适配面（LOSCFG_POSIX_API，WS63/hi3322=y）；
 * newlib kernel-only 板（qemu：libc.a 无 pthread 符号）不编译本组目标，
 * 同标准套件 TEST_ICUNIT_POSIX 的排除口径（见 testsuites/BUILD.gn 注释）。 */
#ifdef LOSCFG_POSIX_API
#define _GNU_SOURCE 1
#include "dtfuzz.h"
#include "osTest.h"
#include "los_task.h"
#include <pthread.h>
#include <sched.h>

static void *FzPosixThreadEntry(void *arg) { (VOID)arg; return NULL; }
static VOID FzOnceFn(VOID) {}
static VOID FzCleanupFn(VOID *arg) { (VOID)arg; }
static VOID FzKeyDtor(void *v) { (VOID)v; }
static pthread_key_t g_fzKey;

static void *FzCancelTargetEntry(void *arg)
{
    (VOID)arg;
    pthread_cleanup_push(FzCleanupFn, NULL);
    (VOID)pthread_setspecific(g_fzKey, (void *)1);
    for (volatile int i = 0; i < 2000000; i++) {} /* 有限忙窗口，可取消 */
    pthread_cleanup_pop(0);
    return NULL;
}

/* ---- create_detach ---- */
static int PthreadCreateDetachOneInput(const uint8_t *data, size_t size)
{
    (VOID)data; (VOID)size;
    pthread_t tid;
    if (pthread_create(&tid, NULL, FzPosixThreadEntry, NULL) == 0) {
        (VOID)pthread_detach(tid); /* 自主退出+栈异步回收，引擎周期让渡兜底 */
    }
    return 0;
}
static const UINT8 kCreateDetachSeed[] = { 0x00 };
static const DtfuzzTarget kCreateDetach = {
    "pthread_create_detach", PthreadCreateDetachOneInput, kCreateDetachSeed, sizeof(kCreateDetachSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzPosixCreateDetach, "ItDtfuzzPosixCreateDetach", kCreateDetach, TEST_LIB, TEST_FN_COMPAT_POSIX)

/* ---- create_join ---- */
static int PthreadCreateJoinOneInput(const uint8_t *data, size_t size)
{
    (VOID)data; (VOID)size;
    pthread_t tid;
    if (pthread_create(&tid, NULL, FzPosixThreadEntry, NULL) == 0) {
        (VOID)pthread_join(tid, NULL);
    }
    return 0;
}
static const UINT8 kCreateJoinSeed[] = { 0x00 };
static const DtfuzzTarget kCreateJoin = {
    "pthread_create_join", PthreadCreateJoinOneInput, kCreateJoinSeed, sizeof(kCreateJoinSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzPosixCreateJoin, "ItDtfuzzPosixCreateJoin", kCreateJoin, TEST_LIB, TEST_FN_COMPAT_POSIX)

/* ---- self_equal: self/equal + 字节选择辅助 API + 低频 cancel 段 ---- */
static int PthreadSelfOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    pthread_t me = pthread_self();
    (VOID)pthread_equal(me, me);
    switch (data[0] % 8) {
        case 0: {
            static pthread_once_t once = PTHREAD_ONCE_INIT;
            (VOID)pthread_once(&once, FzOnceFn);
            break;
        }
        case 1: {
            struct sched_param sp = {0};
            int pol = 0;
            sp.sched_priority = (INT32)(DtfuzzRdU32(data, size, 0) % 40);
            (VOID)pthread_setschedparam(me, SCHED_RR, &sp);
            (VOID)pthread_getschedparam(me, &pol, &sp);
            break;
        }
        case 2:
            (VOID)pthread_setschedprio(me, (INT32)(DtfuzzRdU32(data, size, 0) % 40));
            break;
        case 3:
            (VOID)pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, NULL);
            break;
        case 4: {
            char nm[16] = {0};
            (VOID)pthread_setname_np(me, "fz");
            (VOID)pthread_getname_np(me, nm, sizeof(nm));
            break;
        }
        case 5: {
            pthread_key_t k;
            int i = 0;
            if (pthread_key_create(&k, NULL) == 0) {
                (VOID)pthread_setspecific(k, &i);
                (VOID)pthread_getspecific(k);
                (VOID)pthread_key_delete(k);
            }
            break;
        }
        case 6: { /* cancel 路径：cleanup 仅子线程内（问题39 约束） */
            if (pthread_key_create(&g_fzKey, FzKeyDtor) == 0) {
                pthread_t tc;
                if (pthread_create(&tc, NULL, FzCancelTargetEntry, NULL) == 0) {
                    LOS_TaskDelay(2); /* 让子线程注册 key/cleanup */
                    (VOID)pthread_cancel(tc);
                    (VOID)pthread_join(tc, NULL);
                }
                (VOID)pthread_key_delete(g_fzKey);
            }
            break;
        }
        case 7:
            (VOID)pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
            break;
        default:
            break;
    }
    return 0;
}
static const UINT8 kSelfSeed[] = { 0x00, 0, 0, 0 };
static const DtfuzzTarget kSelf = {
    "pthread_self_equal", PthreadSelfOneInput, kSelfSeed, sizeof(kSelfSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzPosixSelfEqual, "ItDtfuzzPosixSelfEqual", kSelf, TEST_LIB, TEST_FN_COMPAT_POSIX)

VOID ItSuiteDtfuzzPosixPthread(VOID)
{
    ItDtfuzzPosixCreateDetach();
    ItDtfuzzPosixCreateJoin();
    ItDtfuzzPosixSelfEqual();
}
#endif /* LOSCFG_POSIX_API */
