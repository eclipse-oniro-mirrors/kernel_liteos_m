/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

#include "osTest.h"
#include "It_los_trace.h"
#include "It_los_trace_scn.h"

/* 场景用例共享全局(声明与槽位语义见 It_los_trace_scn.h; iCunit 顺序执行+用例入口
 * 自清零/自建自删, 跨用例无残留)——替代原 90 个用例私有 static 全量收敛 */
UINT32 g_traceSem[TRACE_SCN_SEM_SLOT];
UINT32 g_traceMux;
UINT32 g_traceQueue;
EVENT_CB_S g_traceEvent;
volatile UINT32 g_traceFlag[TRACE_SCN_FLAG_SLOT];
volatile UINT32 g_traceRec[TRACE_SCN_REC_SLOT];
UINT8 g_tracePool[TRACE_SCN_POOL_SIZE] __attribute__((aligned(8)));

VOID ItSuiteLosTrace(VOID)
{
/* [trace 用例执行先决条件] LOSCFG_KERNEL_TRACE 与 LOSCFG_KERNEL_INITCALL 须同时开启:
 * trace 记录器经 LOS_SYS_INIT(OsTraceInitEntry, SYS_INIT_LEVEL_KERNEL) 挂在 sysinitcall
 * 链(los_trace.c), INITCALL 关闭的板 boot 不初始化 trace(001/002 红灯即此因; WS63 曾
 * 被 !1339 误关、target_config.h 置 1 恢复)。宏不同开的板整体不注册本套件, 不再
 * 依赖"用例失败路径副作用承担 LOS_TraceInit"的侥幸初始化(qemu_riscv 曾如此)。
 * [注册组织] 相同调用条件的用例集中一组(20261214 冗余收敛轮, 不按编号序):
 * 无条件组 → BUG_36 组 → 软触发组(!NO_SOFTTRIG 系) → 软触发×板级窗组 → 板级窗组。 */
#if defined(LOSCFG_KERNEL_TRACE) && defined(LOSCFG_KERNEL_INITCALL) && (LOSCFG_KERNEL_INITCALL == 1)

    /* —— 无条件组: 全板执行(接口生命周期+叙事/场景契约族, 001~064 + 多核 067~079) —— */
    ItLosTrace001();
    ItLosTrace002();
    ItLosTrace003();
    ItLosTrace005();
    ItLosTrace006();
    /* 004 须在本组末尾: 故意留 trace STOPPED 态(见其头注 Placement note),
     * 003/005/006 依赖进入时 STARTED; 后续 007 SessionBegin 容忍任意残留态 */
    ItLosTrace004();
    ItLosTrace007();
    ItLosTrace009();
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
    ItLosTrace044();
    ItLosTrace046();
    ItLosTrace048();
    ItLosTrace050();
    ItLosTrace051();
    ItLosTrace052();
    ItLosTrace054();
    ItLosTrace055();
    ItLosTrace056();
    ItLosTrace057();
    ItLosTrace059();
    ItLosTrace060();
    ItLosTrace061();
    ItLosTrace062();
    ItLosTrace063();
    /* 多核批次(trace_multicore, ItLosTrace064~079): 双分支自适应——单核板退化执行, SMP 板真值断言
     * 20261130 场景包含归并: 旧编号 205/208 并入 212(现 070, 分族计数断言形式并入), 详见各用例头注 */
    ItLosTrace064();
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

#if defined(KERNEL_BUG_36_TRACE_SHELLCMD_DUP_REG) && KERNEL_BUG_36_TRACE_SHELLCMD_DUP_REG == 1
    /* —— BUG_36 组: 上游 los_trace.c+shcmd.c 同键双注册未修复前纯上游基座隔离(宏缺失=
     * 不注册); 本仓已消解(单注册)置 1 常跑看护, 宏见 bug_isolate.h —— */
    ItLosTrace047();
#endif

#if !defined(TEST_HWI_TRIG_NO_SOFTTRIG)
    /* —— 软触发注入组: TestHwiTrigger/LOS_HwiTrigger 通道依赖, 无软触发通道板
     * (qemu_riscv riscv_virt PLIC)不注册, 能力宏见 osTest.h —— */
    ItLosTrace043();
    ItLosTrace058();
    ItLosTrace065();
    ItLosTrace066();
#if (LOS_KERNEL_MULTI_HWI_TEST == 1)
    /* 041 需双测试中断号嵌套, WS63 单测试向量板不注册(编译门控同 It_los_trace_041.c) */
    ItLosTrace041();
#endif
#if defined(KERNEL_BUG_26_TRACE_HWI_TICK_FILTER_INEFFECTIVE) && KERNEL_BUG_26_TRACE_HWI_TICK_FILTER_INEFFECTIVE == 1
    /* BUG_26 修复前置隔离: 039/040(原 172/173)断言含 tick 零噪声帧契约, 未修复期间
     * tick IN/OUT 帧穿透默认过滤名单灌入窗口(批次问题记录 20261126_0001) */
    ItLosTrace039();
    ItLosTrace040();
#endif
#endif /* !TEST_HWI_TRIG_NO_SOFTTRIG */

#if defined(KERNEL_BUG_26_TRACE_HWI_TICK_FILTER_INEFFECTIVE) && KERNEL_BUG_26_TRACE_HWI_TICK_FILTER_INEFFECTIVE == 1
#if (!defined(CHIP_HI3322) && !defined(CHIP_WS63) && !defined(TEST_HWI_TRIG_NO_SOFTTRIG)) || \
    ((defined(CHIP_HI3322) || defined(CHIP_WS63)) && \
    defined(KERNEL_BUG_38_TRACE_IDLE_FLOOD) && KERNEL_BUG_38_TRACE_IDLE_FLOOD == 1)
    /* —— BUG_26×板级窗组: 042 注入链+tick 零噪声帧契约, 双板另受 BUG_38 IDLE 洪泛
     * 连坐(20261211 归因修正: 挤出窗二 TASK 帧, 非 0009 软触发), 修复前置 1 恢复 —— */
    ItLosTrace042();
#endif
#endif

#if (!defined(CHIP_HI3322) && !defined(CHIP_WS63) && !defined(TEST_HWI_TRIG_NO_SOFTTRIG)) || \
    ((defined(CHIP_HI3322) || defined(CHIP_WS63)) && \
    defined(KERNEL_BUG_38_TRACE_IDLE_FLOOD) && KERNEL_BUG_38_TRACE_IDLE_FLOOD == 1)
    /* —— 软触发×板级窗组: 045 注入链契约, 双板受 BUG_38 IDLE 洪泛连坐(挤出中断链帧) —— */
    ItLosTrace045();
#endif

#if !defined(CHIP_HI3322) && !defined(CHIP_WS63)
    /* —— 板级窗组(qemu/qemu_riscv 执行): 008/010/049/053 窗口叙事契约, 双板受
     * BUG_38 IDLE 洪泛连坐走下方恢复组 —— */
    ItLosTrace008();
    ItLosTrace010();
    ItLosTrace049();
    ItLosTrace053();
#endif
#if (defined(CHIP_HI3322) || defined(CHIP_WS63)) && \
    defined(KERNEL_BUG_38_TRACE_IDLE_FLOOD) && KERNEL_BUG_38_TRACE_IDLE_FLOOD == 1
    /* —— 板级窗恢复组(hi3322/ws63): BUG_38(idle busy-spin 洪泛)修复前置 1 恢复
     * 008/010(dump 0x4a/0x4b 灌满挤出轮转/延时切出帧)、049(环绕覆盖 taskDelayCnt=0)、
     * 053(快照稳定契约被 IDLE 对漂移打破) —— */
    ItLosTrace008();
    ItLosTrace010();
    ItLosTrace049();
    ItLosTrace053();
#endif

#endif /* trace 先决条件: LOSCFG_KERNEL_TRACE && LOSCFG_KERNEL_INITCALL 双开 */
}
