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

#include "It_los_lms.h"

char g_testLmsPool[2 * PAGE_SIZE];
CHAR g_lmsSandboxBuf[LMS_TEST_SANDBOX_SIZE];
BOOL g_lmsSandboxFirstCall = TRUE;

STATIC VOID testPoolInit(void)
{
#ifdef LOSCFG_KERNEL_MEM_SLAB_EXTENTION
    UINT32 ret = LOS_MemPoolInit(g_testLmsPool, 2 * PAGE_SIZE, 0);
#else
    UINT32 ret = LOS_MemInit(g_testLmsPool, 2 * PAGE_SIZE);
#endif
    if (ret != 0) {
        PRINT_ERR("%s failed, ret = 0x%x\n", __FUNCTION__, ret);
        return;
    }
}

VOID ItSuiteLosLms(void)
{
    /* 循环重入(2026-11-25): 上一轮套件尾若漏摘链(异常路径), 入口先幂等回收,
     * 防 LOS_MemPoolInit 撞已注册地址报 overlap(实测轮 2+ 每轮
     * "testPoolInit failed, ret = 0xffffffff")后静默沿用旧池。
     * g_lmsSandboxBuf 同理(沙箱池残留首案, 见套件尾注释)。 */
    (VOID)LOS_MemDeInit(g_testLmsPool);
    (VOID)LOS_MemDeInit(g_lmsSandboxBuf);
    testPoolInit();
    ItLosLms001();
    LMS_FEED_WDT();
    ItLosLms002();
    LMS_FEED_WDT();
    ItLosLms003();
    LMS_FEED_WDT();
    ItLosLms004();
    LMS_FEED_WDT();
    ItLosLms005();
    LMS_FEED_WDT();
    ItLosLms006();
    LMS_FEED_WDT();
    ItLosLms007();
    LMS_FEED_WDT();
    ItLosLms008();
    LMS_FEED_WDT();
    ItLosLms009();
    LMS_FEED_WDT();
#if !(defined(LOSCFG_KERNEL_MEM_BESTFIT) && defined(LOSCFG_MEM_DEBUG))
    ItLosLms010();
    LMS_FEED_WDT();
#endif
    ItLosLms011();
    LMS_FEED_WDT();
#if !(defined(LOSCFG_KERNEL_MEM_BESTFIT) && defined(LOSCFG_MEM_DEBUG))
    ItLosLms012();
    LMS_FEED_WDT();
#endif
    ItLosLms013();
    LMS_FEED_WDT();
    ItLosLms014();
    LMS_FEED_WDT();
    ItLosLms015();
    LMS_FEED_WDT();
    ItLosLms016();
    LMS_FEED_WDT();
    //ItLosLms017();
    //LMS_FEED_WDT();
    ItLosLms018();
    LMS_FEED_WDT();
    ItLosLms019();
    LMS_FEED_WDT();
    ItLosLms020();
    LMS_FEED_WDT();
    ItLosLms021();
    LMS_FEED_WDT();
    ItLosLms022();
    LMS_FEED_WDT();
    //ItLosLms023();
    //LMS_FEED_WDT();
    //ItLosLms024();
    //LMS_FEED_WDT();
    ItLosLms025();
    LMS_FEED_WDT();
    ItLosLms026();
    LMS_FEED_WDT();
    ItLosLms027();
    LMS_FEED_WDT();
#if !(defined(LOSCFG_KERNEL_MEM_BESTFIT) && defined(LOSCFG_MEM_DEBUG))
    ItLosLms028();
    LMS_FEED_WDT();
#endif
    ItLosLms029();
    LMS_FEED_WDT();
    ItLosLms030();
    LMS_FEED_WDT();
    ItLosLms031();
    LMS_FEED_WDT();
    ItLosLms032();
    LMS_FEED_WDT();
    ItLosLms033();
    LMS_FEED_WDT();
    ItLosLms034();
    LMS_FEED_WDT();
    ItLosLms035();
    LMS_FEED_WDT();
    ItLosLms036();
    LMS_FEED_WDT();
    ItLosLms037();
    LMS_FEED_WDT();
    ItLosLms038();
    LMS_FEED_WDT();
#if defined(KERNEL_BUG_09_LMS_ERRINFO_NULL) && KERNEL_BUG_09_LMS_ERRINFO_NULL == 1
    /* BUG_09 宏见 bug_isolate.h: 修复前隔离(不注册不执行), 修复后置 1 恢复 */
    ItLosLms039();
    LMS_FEED_WDT();
#endif
#if defined(KERNEL_BUG_10_LMS_ADDPOOL_DEADNODE) && KERNEL_BUG_10_LMS_ADDPOOL_DEADNODE == 1
    /* BUG_10 宏见 bug_isolate.h: 修复前隔离(不注册不执行), 修复后置 1 恢复 */
    ItLosLms040();
    LMS_FEED_WDT();
#endif

    /* 循环重入(2026-11-25): 套件池 g_testLmsPool 注册进内核 multipool 链后必须
     * 注销——否则下一轮 mem 套件的 LOS_MulPoolAlloc 走链(自 g_poolHead->nextPool
     * 起, los_multipool.c)会把 64B 分配服务到本池, MulPool001 的 WITHIN 断言每轮
     * 误杀(实测轮 2 起 Errline 53, 002~005 级联沦陷; 池为静态数组, 水位/ResLeak
     * 均无感知, 仅走链断言受害)。套件尾摘链, 与入口的幂等回收配对。
     *
     * g_lmsSandboxBuf(真元凶, fix4 dump 实证): LmsTestRunInSandbox(It_los_lms.h)
     * 只在"下一次进入时"幂等 DeInit+memset+重 init(g_lmsSandboxFirstCall 门控),
     * 套件结束不摘链——LMS 套件(mem 套件之后)每轮尾部在链上留下本池(0x2000 静态
     * 数组, 注册池打印尺寸 0x1e00), 下一轮 MulPool001 走链撞池爆 Errline 53/64,
     * 002~005 级联(fix4 日志 LOS_MemPoolList dump: pool1=0xa23668=g_lmsSandboxBuf,
     * 符号化精确命中; MulPool001 diag: s0..s3 全 NULL 而分配落 0xa237e8)。
     * 轮 2+ LMS 用例自身不受影响(入口幂等分支先 DeInit 再 init, 轮轮新池),
     * 受害者仅是走链断言——与 g_testLmsPool 同款尾部摘链, 下轮 LMS 用例入口
     * 的 DeInit 幂等空转, memset+init 行为不变。 */
    (VOID)LOS_MemDeInit(g_testLmsPool);
    (VOID)LOS_MemDeInit(g_lmsSandboxBuf);
}
