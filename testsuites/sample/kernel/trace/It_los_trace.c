/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of the conditions and the following disclaimer in the documentation and/or other materials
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

#include "osTest.h"
#include "It_los_trace.h"

VOID ItSuiteLosTrace(VOID)
{
    ItLosTrace001();
    ItLosTrace002();
    ItLosTrace003();
    ItLosTrace005();
    ItLosTrace006();
    ItLosTrace004();
    ItLosTrace007();
    ItLosTrace008();
    ItLosTrace009();
    ItLosTrace010();
    ItLosTrace011();
    ItLosTrace012();
    ItLosTrace013();
    ItLosTrace014();
    ItLosTrace015();
    ItLosTrace016();
    ItLosTrace017();
    ItLosTrace018();
    ItLosTrace019();
    ItLosTrace020();
    ItLosTrace021();
    ItLosTrace022();
    ItLosTrace023();
    ItLosTrace024();
    ItLosTrace025();
    ItLosTrace026();
    ItLosTrace027();
    ItLosTrace028();
    ItLosTrace029();
    ItLosTrace030();
    ItLosTrace031();
    ItLosTrace032();
    ItLosTrace033();
    ItLosTrace034();
    ItLosTrace035();
    ItLosTrace036();
    ItLosTrace037();
    ItLosTrace038();
#if (LOS_KERNEL_MULTI_HWI_TEST == 1)
    /* 041 需双测试中断号嵌套, WS63 单测试向量板不注册(编译门控同 It_los_trace_041.c) */
    ItLosTrace041();
#endif
#if defined(KERNEL_BUG_26_TRACE_HWI_TICK_FILTER_INEFFECTIVE) && KERNEL_BUG_26_TRACE_HWI_TICK_FILTER_INEFFECTIVE == 1
    /* BUG_26 修复前置隔离: 039/040/042(原 172/173/175)断言含 tick 零噪声帧契约, 未修复期间
     * tick(15) IN/OUT 帧穿透默认过滤名单灌入窗口(批次问题记录 20261126_0001) */
    ItLosTrace039();
    ItLosTrace040();
    ItLosTrace042();
#endif
    ItLosTrace043();
    ItLosTrace044();
    ItLosTrace045();
    ItLosTrace046();
#if defined(KERNEL_BUG_36_TRACE_SHELLCMD_DUP_REG) && KERNEL_BUG_36_TRACE_SHELLCMD_DUP_REG == 1
    /* BUG 宏见 bug_isolate.h: 上游 los_trace.c+shcmd.c 同键双注册(BUG_36)未修复
     * 前纯上游基座隔离(宏缺失=不注册); 本仓已消解(单注册)置 1 常跑看护 */
    ItLosTrace047();
#endif
    ItLosTrace048();
    ItLosTrace049();
    ItLosTrace050();
    ItLosTrace051();
    ItLosTrace052();
    ItLosTrace053();
    ItLosTrace054();
    ItLosTrace055();
    ItLosTrace056();
    ItLosTrace057();
    ItLosTrace058();
    ItLosTrace059();
    ItLosTrace060();
    ItLosTrace061();
    ItLosTrace062();
    ItLosTrace063();
    /* 多核批次(trace_multicore, ItLosTrace064~079): 双分支自适应——单核板退化执行, SMP 板真值断言
     * 20261130 场景包含归并: 旧编号 205/208 并入 212(现 070, 分族计数断言形式并入), 详见各用例头注 */
    ItLosTrace064();
    ItLosTrace065();
    ItLosTrace066();
    ItLosTrace067();
    ItLosTrace068();
    ItLosTrace069();
    ItLosTrace070();
    ItLosTrace071();
    ItLosTrace072();
    ItLosTrace073();
    ItLosTrace074();
    ItLosTrace075();
    ItLosTrace076();
    ItLosTrace077();
    ItLosTrace078();
    ItLosTrace079();
}
