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

#ifdef LOSCFG_KERNEL_MEM_BESTFIT

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */


/* LOS_MemCheckLevelGet/Set declarations are guarded by
 * LOSCFG_BASE_MEM_NODE_SIZE_CHECK in los_memory.h (not enabled in this
 * config) but the functions are always compiled in bestfit. Declare
 * them locally. */
extern UINT8 LOS_MemCheckLevelGet(VOID);
extern UINT32 LOS_MemCheckLevelSet(UINT8 checkLevel);
extern UINT32 LOS_MemNodeSizeCheck(VOID *pool, VOID *ptr, UINT32 *totalSize, UINT32 *availSize);
#ifndef LOS_MEM_CHECK_LEVEL_LOW
#define LOS_MEM_CHECK_LEVEL_LOW 0
#endif
#ifndef LOS_MEM_CHECK_LEVEL_HIGH
#define LOS_MEM_CHECK_LEVEL_HIGH 1
#endif
#ifndef LOS_MEM_CHECK_LEVEL_DISABLE
#define LOS_MEM_CHECK_LEVEL_DISABLE 0xff
#endif

#define MEM_TC317_POOL_SIZE 0x1000
#define MEM_TC317_MOD_A     1
#define MEM_TC317_MOD_B     2

STATIC UINT8 g_memOutTC317[0x40] __attribute__((aligned(8)));

/* Summary: MemPoolInit/MemTaskIdGet/MemAlloc/MemFree(g_memTcPoolA); expects OK/(UINTPTR)NULL, sysPtr!=NULL. */
static UINT32 TestCase(VOID)
{
    UINT32 ret;
    VOID *ptr = NULL;
    VOID *ptrRe = NULL;
    VOID *sysPtr = NULL;
    UINT32 taskId;
    LOS_MEM_POOL_STATUS poolStatus = {0};

    ret = LOS_MemPoolInit(g_memTcPoolA, MEM_TC317_POOL_SIZE, 0);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    sysPtr = LOS_MemAlloc((VOID *)LOSCFG_SYS_HEAP_ADDR, 0x40);
    ICUNIT_GOTO_NOT_EQUAL(sysPtr, NULL, 0, EXIT);
    taskId = LOS_MemTaskIdGet(sysPtr);
    ICUNIT_GOTO_WITHIN_EQUAL(taskId, 0, LOSCFG_BASE_CORE_TSK_LIMIT, taskId, EXIT);

    ret = LOS_MemFree((VOID *)LOSCFG_SYS_HEAP_ADDR, sysPtr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    sysPtr = NULL;

    taskId = LOS_MemTaskIdGet(g_memOutTC317);
    ICUNIT_GOTO_EQUAL(taskId, OS_INVALID, taskId, EXIT);

    ptr = LOS_MemAlloc(g_memTcPoolA, 0x40);
    ICUNIT_GOTO_NOT_EQUAL(ptr, NULL, 0, EXIT);

#if (LOSCFG_BASE_MEM_NODE_SIZE_CHECK == 1)
    UINT32 totalSize = 0;
    UINT32 availSize = 0;
    UINT8 oldLevel;
    oldLevel = LOS_MemCheckLevelGet();
    ret = LOS_MemCheckLevelSet(LOS_MEM_CHECK_LEVEL_LOW);
    if (ret == LOS_OK) {
        ret = LOS_MemNodeSizeCheck(g_memTcPoolA, ptr, &totalSize, &availSize);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        ICUNIT_GOTO_WITHIN_EQUAL(availSize, 1, totalSize, availSize, EXIT);

        ret = LOS_MemNodeSizeCheck(g_memTcPoolA, (VOID *)((UINTPTR)ptr + 1), &totalSize, &availSize);
        ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    }

    ret = LOS_MemCheckLevelSet(LOS_MEM_CHECK_LEVEL_HIGH);
    if (ret == LOS_OK) {
        ret = LOS_MemNodeSizeCheck(g_memTcPoolA, ptr, &totalSize, &availSize);
        ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
        ICUNIT_GOTO_WITHIN_EQUAL(availSize, 1, totalSize, availSize, EXIT);

        ret = LOS_MemNodeSizeCheck(g_memTcPoolA, (VOID *)g_memOutTC317, &totalSize, &availSize);
        ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);
    }
    (VOID)LOS_MemCheckLevelSet(oldLevel);
#endif

    ptrRe = LOS_MemMrealloc(g_memTcPoolA, NULL, 0x80, MEM_TC317_MOD_A);
    ICUNIT_GOTO_NOT_EQUAL(ptrRe, NULL, 0, EXIT);

    ptrRe = LOS_MemMrealloc(g_memTcPoolA, ptrRe, 0, MEM_TC317_MOD_A);
    ICUNIT_GOTO_EQUAL((UINTPTR)ptrRe, (UINTPTR)NULL, (UINTPTR)ptrRe, EXIT);

    ptrRe = LOS_MemMrealloc(g_memTcPoolA, ptr, 0x100, MEM_TC317_MOD_B);
    ICUNIT_GOTO_NOT_EQUAL(ptrRe, NULL, 0, EXIT);
    ptr = ptrRe;

    ptrRe = LOS_MemMrealloc(g_memTcPoolA, (VOID *)((UINTPTR)ptr + 2), 0x40, MEM_TC317_MOD_A);
    ICUNIT_GOTO_EQUAL((UINTPTR)ptrRe, (UINTPTR)NULL, (UINTPTR)ptrRe, EXIT);

    ret = LOS_MemMfree(g_memTcPoolA, ptr, MEM_TC317_MOD_A);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ptr = NULL;

    ret = LOS_MemMfree(g_memTcPoolA, (VOID *)((UINTPTR)g_memTcPoolA + 0x11), MEM_TC317_MOD_A);
    ICUNIT_GOTO_NOT_EQUAL(ret, LOS_OK, ret, EXIT);

    /* ---- 5: LOS_MemInfoGet / LOS_MemRealloc ---- */
    ptr = LOS_MemAlloc(g_memTcPoolA, 0x80);
    ICUNIT_GOTO_NOT_EQUAL(ptr, NULL, 0, EXIT);

    ret = LOS_MemInfoGet(g_memTcPoolA, &poolStatus);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(poolStatus.totalUsedSize + poolStatus.totalFreeSize, 0, 0, EXIT);

    ptrRe = LOS_MemRealloc(g_memTcPoolA, ptr, 0x40);
    ICUNIT_GOTO_NOT_EQUAL(ptrRe, NULL, 0, EXIT);
    ptr = ptrRe;

    ptrRe = LOS_MemRealloc(g_memTcPoolA, ptr, 0x200);
    ICUNIT_GOTO_NOT_EQUAL(ptrRe, NULL, 0, EXIT);
    ptr = ptrRe;

    ret = LOS_MemFree(g_memTcPoolA, ptr);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ptr = NULL;

    ret = LOS_MemDeInit(g_memTcPoolA);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    return LOS_OK;

EXIT:
    if (sysPtr != NULL) {
        (VOID)LOS_MemFree((VOID *)LOSCFG_SYS_HEAP_ADDR, sysPtr);
    }
    if (ptr != NULL) {
        (VOID)LOS_MemFree(g_memTcPoolA, ptr);
    }
#if (LOSCFG_BASE_MEM_NODE_SIZE_CHECK == 1)
    (VOID)LOS_MemCheckLevelSet(oldLevel);
#endif
    (VOID)LOS_MemDeInit(g_memTcPoolA);
    return LOS_NOK;
}

/**
 * @ingroup TEST_FN_KERNEL_DYNMEM
 * @par TestCase_Number
 * ItLosMem317
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_MemTaskIdGet/LOS_MemNodeSizeCheck/LOS_MemMrealloc/LOS_MemMfree/LOS_MemInfoGet/LOS_MemRealloc (bestfit)
 * @par TestCase_Pretreatment_Condition
 * bestfit memory (the board).
 * @par TestCase_Test_Steps
 * step1: TaskIdGet on system-pool used/freed/foreign pointers.
 * step2: check level LOW/HIGH, NodeSizeCheck valid/misaligned/foreign pointers.
 * step3: Mrealloc NULL/size-0/cross-module/misaligned; Mfree normal/misaligned; InfoGet; Realloc shrink/grow.
 * @par TestCase_Expected_Result
 * 1.Defensive branches return expected error codes; normal branches follow contract.
 * 2.Own pool always de-inited on any exit path.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * null
 */

#endif /* LOSCFG_KERNEL_MEM_BESTFIT */

VOID ItLosMem317(VOID)
{
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    TEST_ADD_CASE("ItLosMem317", TestCase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL1, TEST_FUNCTION);
#endif
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
