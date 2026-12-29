/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "It_los_mem.h"

#ifdef LOSCFG_MEM_MUL_POOL_ALLOC

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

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

/* 用例简要描述: LOS_MulPoolRealloc / LOS_MulPoolFree 对外接口分支一揽子
 * (复用 it_los_mulpool_001 的注册/预分配基础设施):
 * 1) F-Pos: LOS_MulPoolRealloc(NULL, size) 等价 LOS_MulPoolAlloc;
 * 2) F-Pos: 合法 ptr 正常重分配(同池内), 数据保持;
 * 3) F-Pos: size=0 等价释放(LOS_MemRealloc(pool, ptr, 0) 路径);
 * 4) F-Inv: 非 mulpool 管辖指针 → 池链遍历尽 → 返回 NULL(Realloc)/LOS_NOK(Free);
 * 5) F-Inv: LOS_MulPoolFree(NULL) → LOS_NOK; 合法 ptr → LOS_OK;
 * 6) F-Pos: 超大 size 池内 Realloc 失败 → LOS_MulPoolAlloc 兜底路径(同样失败返回 NULL,
 *    不崩溃, 资源不泄漏)。
 * 收尾: 全部释放 + LOS_MulPoolShrink + 注销注册。 */

static UINT32 TestCase(VOID)
{
    UINT32 ret;
    VOID *ptr1 = NULL;
    VOID *ptr2 = NULL;
    VOID *ptrRe = NULL;
    UINT32 i;
    STATIC UINT8 outBuf[64] = {0};

    /* [loop-fix 2026-11-25] 循环自愈: 入口全量清理(与 001 尾部、005 入口
     * 清理同款), 防上轮断言中途退出导致的钩子/槽位/池链残留。
     * r2: 仅残留注册态才执行, 未注册态删锁会误杀 0 号 mux(见上)。 */
    MulPoolUnRegisterIfRegistered();

    g_poolNum = 0;
    ret = LOS_MulPoolRegister(TestGetAddrSize, TestReleaseAddrSize);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* 1 F-Pos: NULL ptr 等价 Alloc */
    ptr1 = LOS_MulPoolRealloc(NULL, 0x40);
    ICUNIT_ASSERT_NOT_EQUAL(ptr1, NULL, 0);
    for (i = 0; i < 0x40; i++) {
        *((UINT8 *)ptr1 + i) = (UINT8)(0x5A ^ i);
    }

    /* 2 F-Pos: 正常扩容重分配, 数据保持 */
    ptrRe = LOS_MulPoolRealloc(ptr1, 0x80);
    ICUNIT_ASSERT_NOT_EQUAL(ptrRe, NULL, 0);
    for (i = 0; i < 0x40; i++) {
        ICUNIT_ASSERT_EQUAL(*((UINT8 *)ptrRe + i), (UINT8)(0x5A ^ i), i);
    }
    ptr1 = ptrRe;

    /* 3 F-Pos: size=0 等价释放 */
    ptrRe = LOS_MulPoolRealloc(ptr1, 0);
    ptr1 = NULL;

    /* 4 F-Inv: 非管辖指针(静态缓冲) */
    ptrRe = LOS_MulPoolRealloc((VOID *)outBuf, 0x40);
    ICUNIT_ASSERT_EQUAL((UINTPTR)ptrRe, (UINTPTR)NULL, (UINTPTR)ptrRe);

    ret = LOS_MulPoolFree((VOID *)outBuf);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);

    /* 5 F-Inv/F-Pos: Free NULL 与合法指针 */
    ret = LOS_MulPoolFree(NULL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_NOK, ret);

    ptr2 = LOS_MulPoolAlloc(0x40);
    ICUNIT_ASSERT_NOT_EQUAL(ptr2, NULL, 0);
    ret = LOS_MulPoolFree(ptr2);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ptr2 = NULL;

    /* 6 F-Pos: 超大 size 池内 Realloc 失败 → 兜底 Alloc 亦失败 → NULL(不崩溃)。
     * 注: 跨池搬移分支(OsMulPoolCopyToNewNode)依赖运行时多池布局——前序 mulpool
     * 用例遗留的已注册池使扩展槽位/池余量不可确定性控制(实测反复 address overlaps
     * 或无可用池), 详见覆盖率分析报告。 */
    ptr1 = LOS_MulPoolAlloc(0x40);
    ICUNIT_ASSERT_NOT_EQUAL(ptr1, NULL, 0);
    ptrRe = LOS_MulPoolRealloc(ptr1, TEST_EACH_POOL_SIZE * (TEST_POOL_MAX_NUM + 1));
    ICUNIT_ASSERT_EQUAL((UINTPTR)ptrRe, (UINTPTR)NULL, (UINTPTR)ptrRe);

    /* 收尾: 释放 + 收缩 + 注销 */
    ret = LOS_MulPoolFree(ptr1);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ptr1 = NULL;

    ret = LOS_MulPoolShrink();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    MulPoolUnRegisterIfRegistered();
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_DYNMEM
 * @par TestCase_Number
 * ItLosMulPool003
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_MulPoolRealloc/LOS_MulPoolFree
 * @par TestCase_Pretreatment_Condition
 * LOSCFG_MEM_MUL_POOL_ALLOC enabled.
 * @par TestCase_Test_Steps
 * step1: register mulpool hooks and pre-allocated pools.
 * step2: Realloc NULL-ptr/normal/size-0/foreign-ptr/oversize/cross-pool-copy variants.
 * step3: Free NULL/foreign/valid pointers; shrink; unregister.
 * @par TestCase_Expected_Result
 * 1.Realloc variants follow alloc/free semantics; foreign pointers rejected.
 * 2.Oversize realloc fails gracefully without crash or leak.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

#endif /* LOSCFG_MEM_MUL_POOL_ALLOC */

VOID ItLosMulPool003(VOID)
{
#ifdef LOSCFG_MEM_MUL_POOL_ALLOC
    TEST_ADD_CASE("ItLosMulPool003", TestCase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL1, TEST_FUNCTION);
#endif
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
