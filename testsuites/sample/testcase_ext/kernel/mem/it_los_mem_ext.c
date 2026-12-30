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
/*
 * Extension test cases split from it_los_mem.c: ItSuiteLosMem() calls only cases that are not part of the
 * LINUX baseline. osTest.c reaches it through the extension entry points when LOSCFG_TEST_SUITE_EXTENSION is set.
 */
#include "It_los_mem.h"
#include "los_memory_pri.h" /* OsMemMulPool* 纯链原语(mulpool 外源池隔离 helper) */

VOID ItSuiteLosMemExt(void)
{
    MemStart();
#ifdef LOSCFG_KERNEL_SMP
    ItSmpLosMem001();
    ItSmpLosMem002();
    ItSmpLosMem003();
    ItSmpLosMem005();
#if defined(LOSCFG_KERNEL_SMP) && defined(LOSCFG_MEM_FREE_BY_TASKID)
    ItSmpLosMem006();
#endif
    ItSmpLosMem007();
#endif
    ItLosMem048(); /* LOS_MemInfoGet */
#if defined(LOSCFG_KERNEL_MEM_TLSF) || defined(LOSCFG_KERNEL_MEM_BESTFIT)
    ItLosMem049(); /* LOS_MemFreeNodeShow */
#endif
#ifdef LOSCFG_MEM_MUL_POOL
    ItLosMem050(); /* LOS_MemPoolList + LOS_MemDeInit */
#endif
#ifdef LOSCFG_KERNEL_MEM_TLSF
    ItLosMem051(); /* LOS_MemUnlockEnable (TLSF only) */
#ifdef LOSCFG_MEM_LEAKCHECK
    ItLosMem052(); /* LOS_MemUsedNodeShow */
    ItLosMem318(); /* LOS_MemUsedNodeShow NULL pool early-return (TLSF+LEAKCHECK only) */
#endif
    ItLosMem319(); /* LOS_MemFreeNodeShow: free-list middle-node delete + small-bucket print */
    ItLosMem320(); /* LOS_MemAllocAlign/Free fuzz: bad gap word (TLSF only) */
    ItLosMem321(); /* LOS_MemFree fuzz: free-node ptr.prev out of range (TLSF only) */
#endif
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    ItLosMem053(); /* LOS_MemPoolInit */
    ItLosMem054(); /* LOS_MemFreeBlksGet + LOS_MemUsedBlksGet */
    ItLosMem055(); /* LOS_MemTaskIdGet + LOS_MemLastUsedGet */
#endif
#if defined(LOSCFG_KERNEL_MEM_BESTFIT) && (LOSCFG_BASE_MEM_NODE_SIZE_CHECK == 1)
    ItLosMem056(); /* LOS_MemNodeSizeCheck + LOS_MemCheckLevelSet/Get */
#endif
#if defined(LOSCFG_KERNEL_MEM_BESTFIT) && defined(LOSCFG_MEM_MUL_MODULE)
    ItLosMem057(); /* LOS_MemMalloc/MallocAlign/Mfree/Mrealloc/MusedGet */
#endif
#ifdef LOSCFG_KERNEL_MEM_SLAB_EXTENTION
    ItLosMem322(); /* LOS_SlabSizeCfg: cross-32bit-word bitmap, 33 allocs (slab) */
    ItLosMem323(); /* LOS_SlabSizeCfg: slab class alloc failure -> bestfit fallback (slab) */
#endif
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    ItLosMem324(); /* LOS_MemPoolInit: unaligned size warning + aligned down (bestfit) */
    ItLosMem325(); /* g_MALLOC_HOOK: hook fired once per alloc (bestfit) */
#endif
#if defined(LOSCFG_KERNEL_MEM_BESTFIT) && defined(LOSCFG_MEM_MUL_MODULE)
    ItLosMem326(); /* LOS_MemMalloc/Mfree fuzz: bad gap word (bestfit+mulmodule) */
#endif
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    ItLosMem327(); /* LOS_MemAllocAlign/Free fuzz: used|aligned gap word (bestfit) */
#endif
#if defined(LOSCFG_KERNEL_MEM_BESTFIT) && (defined(LOSCFG_MEM_DEBUG) || defined(LOSCFG_MEM_TASK_STAT))
    ItLosMem328(); /* LOS_MemInfoGet/PoolList fuzz: END-node magic broken (bestfit) */
#endif
#if defined(LOSCFG_KERNEL_MEM_BESTFIT) && defined(LOSCFG_BASE_MEM_NODE_INTEGRITY_CHECK)
    ItLosMem329(); /* LOS_MemIntegrityCheck fuzz: dlink head pstPrev broken (bestfit) */
#endif
#ifdef LOSCFG_KERNEL_MEM_BESTFIT
    ItLosMem330(); /* LOS_MemTaskIdGet: freed-node + END-address miss branches (bestfit) */
    ItLosMem331(); /* LOS_MemLastUsedGet: used-last-neighbor exact value (bestfit) */
#endif
#if defined(LOSCFG_KERNEL_MEM_TLSF) && defined(LOSCFG_MEM_FREE_BY_TASKID)
    ItLosMem058(); /* LOS_MemFreeByTaskID */
#endif
#if (LOS_KERNEL_TEST_FULL == 1)
    ItLosTick002();
    ItLosTick003();
    ItLosTick004();
    ItLosTick005();
    ItLosTick006();
    ItLosTick007();
    ItLosTick008();
    ItLosTick009();
    ItLosTick010();
    ItLosTick011();
    ItLosTick012();
    ItLosTick013();
    /* Isolated: a normal case that must be enabled manually to verify. */
    TEST_CASE_ISOLATE(ItLosTick014());
    ItLosTick015(); /* LOS_SleepTicksGet 安全版(规避问题13的延时态任务删除) */
    ItLosTick016(); /* OsCpuTick2MS/OsCpuTick2US NULL 拒绝 + 换算契约 */
    ItLosTick017(); /* LOS_TickTimerRegister 参数校验分支 */
    ItLosTick018(); /* LOS_Tick2MS 结果超 32 位时饱和返回 UINT32_MAX */
    ItLosMem301();
    ItLosMem310(); /* LOS_Membox Alloc/Free lifecycle + StatisticsGet (membox) */
    ItLosMem311(); /* LOS_MemboxClr (membox) */
    ItLosMem312(); /* SLAB_MSK pool via LOS_MemPoolInit (slab extension) */
    ItLosMem313(); /* bestfit_little defensive behaviors (bestfit_little only) */
    ItLosMem314(); /* bestfit_little LOS_MemRealloc boundaries (bestfit_little only) */
    ItLosMem316(); /* MemInit/PoolInit 校验分支 + Show/Debug 接口(tlsf/bestfit) */
#ifndef __aarch64__
    ItLosMem317(); /* bestfit TaskIdGet/NodeSizeCheck/Mrealloc/Mfree */
#endif
#endif
#if (LOS_KERNEL_TEST_MANUAL == 1) && defined(LOSCFG_KERNEL_MEM_BESTFIT)
    ItLosMem315();
#endif
#ifdef LOSCFG_MEM_MUL_POOL_ALLOC
    ItLosMem332(); /* LOS_MulPool* unregistered-hook rejects: MUST run before ItLosMulPool001
                      (g_poolFlag is irreversible once registered, los_multipool.c:165-184) */
    ItLosMulPool001();
    ItLosMulPool002();
    ItLosMulPool003(); /* LOS_MulPoolRealloc/LOS_MulPoolFree 分支 */
#ifndef __aarch64__
    ItLosMulPool004(); /* LOS_MulPoolRealloc 跨池拷贝(OsMulPoolCopyToNewNode) */
#endif
    ItLosMulPool005(); /* LOS_MulPoolShrink 有占用池跳过 */
#endif
#if defined(LOSCFG_KERNEL_MEM_SLAB_EXTENTION)
    /* Isolated: a normal case that must be enabled manually to verify. */
    TEST_CASE_ISOLATE(ItLosMem333());
#endif
    MemEnd();
}
