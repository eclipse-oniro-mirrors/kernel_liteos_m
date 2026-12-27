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
    UINT32 ret;
    VOID *ptr1 = NULL;
    VOID *ptr2 = NULL;
    VOID *ptr3 = NULL;
    UINT32 allocSize = TEST_EACH_POOL_SIZE / 2;

    /* [loop-fix 2026-11-25] 循环自愈: 上轮任一 mulpool 用例若断言中途
     * 退出, 其尾部清理被跳过, 钩子/槽位/池链残留(flag 仍 REGISTER ->
     * 本例 Register 直接 NOK; 分配落入残留池 -> 地址断言失真)。入口先
     * 清理, 每轮从"未注册 + 空池链"起步; r1 首入为未注册态, 守卫直接
     * 跳过(未注册态删锁会误杀 0 号 mux, 见上方包装注释)。 */
    MulPoolUnRegisterIfRegistered();

    /* [loop-fix diag] r2+ 首挂第一因取证: 入口池槽/注册态快照(2026-11-25) */
    dprintf("[MulPoolDiag] 001 entry: slots 0=%p 1=%p 2=%p\n", g_poolMem[0], g_poolMem[1], g_poolMem[2]);

    g_poolNum = 0;

    ret = LOS_MulPoolRegister(TestGetAddrSize, TestReleaseAddrSize);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* ptr1: small alloc triggers expand pool 0 */
    ptr1 = LOS_MulPoolAlloc(64);
    ICUNIT_ASSERT_NOT_EQUAL(ptr1, NULL, 0);
    /* [loop-fix diag] 首分配落点: hookA 未触发时 slots 全空, ptr1 来自链上
     * 外源池(前序用例 LOS_MemInit 残留), 地址断言 :74 由此失败 */
    dprintf("[MulPoolDiag] 001 ptr1=%p slots 0=%p 1=%p g_poolNum=%u\n",
            ptr1, g_poolMem[0], g_poolMem[1], g_poolNum);
    ICUNIT_ASSERT_WITHIN_EQUAL((UINTPTR)ptr1,
        (UINTPTR)g_poolMem[0], (UINTPTR)g_poolMem[0] + TEST_EACH_POOL_SIZE - 1, 0);

    /* ptr2: large alloc still fits in pool 0 */
    ptr2 = LOS_MulPoolAlloc(allocSize);
    ICUNIT_ASSERT_NOT_EQUAL(ptr2, NULL, 0);
    ICUNIT_ASSERT_WITHIN_EQUAL((UINTPTR)ptr2,
        (UINTPTR)g_poolMem[0], (UINTPTR)g_poolMem[0] + TEST_EACH_POOL_SIZE - 1, 0);

    /* ptr3: pool 0 full, triggers expand pool 1 */
    ptr3 = LOS_MulPoolAlloc(allocSize);
    ICUNIT_ASSERT_NOT_EQUAL(ptr3, NULL, 0);
    ICUNIT_ASSERT_WITHIN_EQUAL((UINTPTR)ptr3,
        (UINTPTR)g_poolMem[1], (UINTPTR)g_poolMem[1] + TEST_EACH_POOL_SIZE - 1, 0);

    (VOID)memset_s(ptr1, 64, 0xAA, 64);
    ICUNIT_ASSERT_EQUAL(*((UINT8 *)ptr1), 0xAA, 0);
    (VOID)memset_s(ptr3, allocSize, 0xCC, allocSize);
    ICUNIT_ASSERT_EQUAL(*((UINT8 *)ptr3), 0xCC, 0);

    ret = LOS_MulPoolFree(ptr1);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_MulPoolFree(ptr2);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ret = LOS_MulPoolFree(ptr3);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = LOS_MulPoolShrink();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    MulPoolUnRegisterIfRegistered();
    return LOS_OK;
}

/* [loop-fix r4] 外源池隔离外壳: 循环 r2+ 链上常驻外源池(FS 域 yaffs 测试盘
 * 124KB)承接 LOS_MulPoolAlloc 的遍历段, 扩池钩子路径不可达, g_poolMem 账本
 * 断言失真(:81 挂后中途 return, 分配滞留外源池逐轮累积)。外壳隔离链上外源
 * 池(池内容零改动), Inner 断言失败也保证挂回。 */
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
 * ItLosMulPool001
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_MulPoolRegister/LOS_MulPoolAlloc/LOS_MulPoolFree/LOS_MulPoolShrink
 * @par TestCase_Pretreatment_Condition
 * NA.
 * @par TestCase_Test_Steps
 * step1: Pre-allocate TEST_POOL_MAX_NUM buffers from system pool for expand.
 * step2: Register hooks, allocate small + large + large to trigger at least 2 pool expansions.
 * step3: Verify each allocation lands in the expected expand pool by address range check.
 * step4: Free all, shrink, unregister, return pre-allocated buffers.
 * @par TestCase_Expected_Result
 * 1.LOS_MulPoolAlloc returns pointers in g_poolAddr[0] for first two allocations.
 * 2.LOS_MulPoolAlloc returns pointer in g_poolAddr[1] for third allocation (pool 0 full).
 * 3.LOS_MulPoolFree and LOS_MulPoolShrink return LOS_OK.
 * @par TestCase_Level
 * Level 0
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

#endif /* LOSCFG_MEM_MUL_POOL_ALLOC */

VOID ItLosMulPool001(VOID)
{
#ifdef LOSCFG_MEM_MUL_POOL_ALLOC
    TEST_ADD_CASE("ItLosMulPool001", TestCase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL0, TEST_FUNCTION);
#endif
}
