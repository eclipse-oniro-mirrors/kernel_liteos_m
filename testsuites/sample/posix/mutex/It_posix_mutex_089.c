/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 * conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
 *
 * THIS SOFTWARE IS PROVIDED BY COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * 用例名称: ItPosixMutex089
 * 用例描述: 定时加锁三类失败错误码
 *
 * 覆盖目标:
 *   lib/posix/src/pthread_mutex.c:
 *     pthread_mutex_timedlock :548   OsMuxPreCheck 拒绝(坏 magic) → EINVAL
 *     pthread_mutex_timedlock :563-567 ERRORCHECK 型自持重复 timedlock → EDEADLK
 *     pthread_mutex_timedlock :568-579 过期绝对超时 → ETIMEDOUT
 *
 * 断言口径:
 *   - 坏 magic(非 0 且非 _MUX_MAGIC)的 mutex: timedlock == EINVAL
 *     （零初始化对象不算"坏"：惰性初始化会补齐它，见 pthread_mutex.c:50-60）
 *   - ERRORCHECK 型: 首次 timedlock(未来 ts) == 0; 二次 timedlock == EDEADLK
 *   - 已过期绝对超时 + 空锁: == ETIMEDOUT(POSIX 契约; 经由
 *     OsGetTickTimeFromNow 的绝对值比较, 过期判断精确到纳秒)
 *
 * 历史说明(已闭环): 初版步骤 3 曾断言"过期 timedlock == 0(锁被获取)"作为
 *   修复前缺陷行为的 tripwire——旧实现把有符号 deadline-now 差存入 UINT64,
 *   负差回绕成巨大正数致 `<= 0` 恒假(死分支), 过期+空锁直接获取成功、
 *   过期+持锁按回绕值长期阻塞。该缺陷已随 timedlock 改用
 *   OsGetTickTimeFromNow(对齐 pthread_cond_timedwait/sem_timedwait)修复,
 *   本断言恢复 POSIX 口径 ETIMEDOUT。
 */

/* 用例简要描述: 定时加锁三类失败错误码 */
#include "It_posix_mutex.h"
#include <time.h>

static UINT32 Testcase(VOID)
{
    /* 非法对象：magic 置非 0 且非 _MUX_MAGIC 的垃圾值。原写法 {0}（magic=0）在
     * LOSCFG_POSIX_MUTEX_LAZY_INIT 下被视为"未初始化但可惰性补齐"，timedlock
     * 会成功（pthread_mutex.c:50-60：C++ 静态守卫锁从不 init，必须放行），
     * 只有非零垃圾 magic 仍由 OsMuxPreCheck 判 EINVAL（pthread_mutex.c:350-361）。 */
    pthread_mutex_t badMux = { 0xBADC0DE5u };
    pthread_mutex_t mux;
    pthread_mutexattr_t attr;
    struct timespec tsFuture = {0};
    struct timespec tsPast = {0};
    struct timespec now = {0};
    INT32 ret;

    /* --- 1. 坏 magic: OsMuxPreCheck :480 → EINVAL --- */
    (VOID)clock_gettime(CLOCK_REALTIME, &now);
    tsFuture.tv_sec = now.tv_sec + 2; /* 2: seconds ahead */
    tsFuture.tv_nsec = now.tv_nsec;
    ret = pthread_mutex_timedlock(&badMux, &tsFuture);
    ICUNIT_ASSERT_EQUAL(ret, EINVAL, ret);

    /* --- 2. ERRORCHECK 重复 timedlock → EDEADLK --- */
    ret = pthread_mutexattr_init(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);
    ret = pthread_mutex_init(&mux, &attr);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);

    ret = pthread_mutex_timedlock(&mux, &tsFuture);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = pthread_mutex_timedlock(&mux, &tsFuture);
    ICUNIT_GOTO_EQUAL(ret, EDEADLK, ret, EXIT);

    ret = pthread_mutex_unlock(&mux);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* --- 3. 已过期绝对超时 + 空锁: POSIX 契约 → ETIMEDOUT --- */
    (VOID)memset_s(&now, sizeof(now), 0, sizeof(now));
    (VOID)clock_gettime(CLOCK_REALTIME, &now);
    (VOID)memset_s(&tsPast, sizeof(tsPast), 0, sizeof(tsPast));
    tsPast.tv_sec = now.tv_sec;
    tsPast.tv_nsec = 0; /* 当前秒起点, 必已过期(now.nsec > 0 时) */
    if (now.tv_nsec == 0) { /* 恰在秒边界: 再退 1 秒保证严格过期 */
        tsPast.tv_sec = now.tv_sec - 1;
    }
    ret = pthread_mutex_timedlock(&mux, &tsPast);
    /* 修复后(经 OsGetTickTimeFromNow): 过期立即 ETIMEDOUT, 不再获取锁 */
    ICUNIT_GOTO_EQUAL(ret, ETIMEDOUT, ret, EXIT);
    /* 佐证锁未被获取: 空锁(muxCount==0) unlock → LOS_MuxPost 判
     * LOS_ERRNO_MUX_INVALID → MapError 映射 EINVAL(非属主释放) */
    ret = pthread_mutex_unlock(&mux);
    ICUNIT_GOTO_EQUAL(ret, EINVAL, ret, EXIT);

    ret = pthread_mutex_destroy(&mux);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_ATTR);
    ret = pthread_mutexattr_destroy(&attr);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return LOS_OK;
EXIT:
    (VOID)pthread_mutex_unlock(&mux);
    (VOID)pthread_mutex_destroy(&mux);
EXIT_ATTR:
    (VOID)pthread_mutexattr_destroy(&attr);
    return LOS_NOK;
}

VOID ItPosixMux089(VOID)
{
    TEST_ADD_CASE("ItPosixMux089", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL1, TEST_FUNCTION);
}
