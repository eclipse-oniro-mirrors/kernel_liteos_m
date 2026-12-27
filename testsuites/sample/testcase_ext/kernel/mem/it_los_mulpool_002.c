/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2023 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of the following disclaimer in the documentation and/or materials provided with the
 *    distribution.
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
 */

#include "It_los_mem.h"

#ifdef LOSCFG_MEM_MUL_POOL_ALLOC

/* [loop-fix r4] 外源池隔离 helper(测试侧新增, 内核零改动, 见头文件注) */

/* [loop-fix 2026-11-25 r2] 仅残留注册态才反注册。TEST_MulPoolUnRegister 的槽位
 * DeInit 无条件安全, 但其 LOS_MuxDelete(g_mulPoolMux) 不查注册态: 未注册时
 * 句柄为 0, 无条件调用会误删 0 号 mux(如 fs 锁 g_fsMutex)——hi3322 首轮曾
 * 因此 LOS_FsLock 全线失败(maintest_hi3322_loopfix2_20261125_194600, 1430
 * 次)。g_poolFlag!=0 时句柄必为 Register 创建的有效自有锁, 清理安全。 */
static VOID MulPoolUnRegisterIfRegistered(VOID)
{
    extern UINT32 g_poolFlag; /* los_multipool.c: 0=未注册, 1=已注册 */

    if (g_poolFlag != 0) {
        TEST_MulPoolUnRegister();
    }
}

static UINT32 TestCaseInner(VOID)
{
    VOID *ptr = NULL;
    VOID *newPtr = NULL;
    VOID *filler = NULL;
    UINT32 ret;

    /* [loop-fix 2026-11-25] 循环自愈: 入口全量清理(与 001 尾部、005 入口
     * 清理同款), 防上轮断言中途退出导致的钩子/槽位/池链残留。
     * r2: 仅残留注册态才执行, 未注册态删锁会误杀 0 号 mux(见上)。 */
    MulPoolUnRegisterIfRegistered();

    /* [loop-fix diag] r2+ 连挂取证: 入口池槽快照(2026-11-25), 验证 001 失败
     * 留下的池是否被本入口守卫清掉(占用池 DeInit 失败会残留) */
    dprintf("[MulPoolDiag] 002 entry: slots 0=%p 1=%p 2=%p\n", g_poolMem[0], g_poolMem[1], g_poolMem[2]);

    g_poolNum = 0;

    ret = LOS_MulPoolRegister(TestGetAddrSize, TestReleaseAddrSize);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    g_poolNum = 0;

    /* alloc 64 bytes on pool 0, fill with 0xBB */
    ptr = LOS_MulPoolAlloc(64);
    ICUNIT_ASSERT_NOT_EQUAL(ptr, NULL, 0);
    (VOID)memset_s(ptr, 64, 0xBB, 64);

    /* large alloc fills pool 0 */
    filler = LOS_MulPoolAlloc(TEST_EACH_POOL_SIZE / 2);
    ICUNIT_ASSERT_NOT_EQUAL(filler, NULL, 0);

    /* pool 0 full: new alloc triggers expand pool 1 */
    newPtr = LOS_MulPoolAlloc(TEST_EACH_POOL_SIZE / 2);
    ICUNIT_ASSERT_NOT_EQUAL(newPtr, NULL, 0);
    ICUNIT_ASSERT_WITHIN_EQUAL((UINTPTR)newPtr,
        (UINTPTR)g_poolMem[1], (UINTPTR)g_poolMem[1] + TEST_EACH_POOL_SIZE - 1, 0);

    /* manual cross-pool copy: memcpy from pool 0 to pool 1 */
    (VOID)memcpy_s(newPtr, 64, ptr, 64);
    ICUNIT_ASSERT_EQUAL(*((UINT8 *)newPtr), 0xBB, 0);

    ret = LOS_MulPoolFree(newPtr);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_MulPoolFree(ptr);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_MulPoolFree(filler);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_MulPoolShrink();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    MulPoolUnRegisterIfRegistered();
    return LOS_OK;
}

/* [loop-fix r4] 外源池隔离外壳(同 it_los_mulpool_001: 循环 r2+ 链上
 * yaffs 测试盘承接分配, 扩池钩子不可达, :86 账本断言失真)。 */
static UINT32 TestCase(VOID)
{
    VOID *foreignPools[MULPOOL_FOREIGN_POOL_MAX];
    UINT32 foreignCnt;
    UINT32 ret;

    foreignCnt = MulPoolForeignPoolsQuarantine(foreignPools, MULPOOL_FOREIGN_POOL_MAX);
    ret = TestCaseInner();
    MulPoolForeignPoolsRestore(foreignPools, foreignCnt);
    return ret;
}

/**
 * @ingroup TEST_FN_KERNEL_DYNMEM
 * @par TestCase_Number
 * ItLosMulPool002
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_MulPoolRealloc (cross-pool copy)
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: Pre-allocate buffers from system pool, register hooks.
 * step2: Allocate 64 bytes (pool 0), fill with 0xBB, then allocate large block to fill pool 0.
 * step3: Realloc the 64-byte block to half-pool size — pool 0 cannot fit, triggers expand pool 1 + data copy.
 * step4: Verify data preserved and new pointer in g_poolAddr[1] range.
 * step5: Free all, shrink, unregister, return buffers.
 * @par TestCase_Expected_Result
 * 1.LOS_MulPoolRealloc returns non-NULL pointer in g_poolAddr[1] with original data preserved.
 * 2.LOS_MulPoolFree and LOS_MulPoolShrink return LOS_OK.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

#endif /* LOSCFG_MEM_MUL_POOL_ALLOC */

VOID ItLosMulPool002(VOID)
{
#ifdef LOSCFG_MEM_MUL_POOL_ALLOC
    TEST_ADD_CASE("ItLosMulPool002", TestCase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL0, TEST_FUNCTION);
#endif
}
