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
 *
 * 产品 BUG 用例隔离宏(全局唯一定义点)。
 *
 * ==================== 机制(20260923 统一) ====================
 * 发现商用代码 BUG 时, 暴露缺陷的用例按"注册点隔离"法接入本文件:
 *   1. 宏统一定义于此(命名 <层>_BUG_<编号>_<摘要>, 层 ∈ KERNEL/POSIX/
 *      CMSIS/FUZZ, 编号沿用隔离清单 BUG_NN, 不复用已消解编号);
 *   2. 隔离点:
 *      a) 独立用例文件(既有或新增, 如 It_posix_signal_094.c、it_*_fuzz.c、
 *         It_los_lms_039/040.c、It_los_tick_014.c): 用例文件保持普通形态
 *         (不裹任何宏, TestCase/注册函数无条件编译), 在聚合/套件注册点
 *         #if 包 ItXxx() 调用 —— 隔离态不调用即不注册不执行;
 *      b) 套件内嵌用例(LITE_TEST_CASE + ADD_TEST_CASE 同文件, 如
 *         cmsis_func_test.c): 定义保持普通形态, 仅守卫注册点
 *         (ADD_TEST_CASE);
 *   3. 守卫统一使用严格形式且必须单独一行: #if defined(<宏>) && <宏> == 1
 *      (仅精确 1 才执行: 未定义/拼写错/误设 2 等一律保持隔离,
 *       与 LOSCFG_XXX == 1 既有风格一致);
 *      多条件场景(如架构限定): 其它条件放外层, BUG 宏守卫单独一行放最里层,
 *      禁止与其它条件合并为一个 #if 表达式;
 *   4. 用例断言必须写"修复后契约"(未修复=红灯), 修复后置 1 即通过;
 *   5. 本文件由 osTest.h 顶层统一 #include(自顶向下), 全部测试翻译单元
 *      自动可见 —— 任何文件不得再散落 #include "bug_isolate.h"
 *      (散落引用曾致聚合守卫读不到宏定义、置 1 无法恢复的隐患)。
 *
 * 宏开关语义(全部一致):
 *   0 = 缺陷未修复: 用例不注册不执行, 基线保持全绿;
 *   1 = 缺陷已修复: 用例恢复注册执行, 作为回归看护用例常跑。
 *
 * 当前隔离清单(缺陷编号见 总览.md 附录 B):
 *   - ItLosTestCmsisKernel008 (BUG_01: osKernelInitialize guard 失效,
 *     仅 qemu/ARM, cmsis_func_test.c:1449 附近)
 *   - ItLosMem013             (BUG_25: bestfit free 路径对非法/已毁节点未校验
 *     即写链, RK3568 从核布局敏感 Data Abort 崩核, 与 20261104_162007(ItLosMux007
 *     插桩崩核)同根因; 问题 20261107_0115)
 *   - ItLosShell007/ItLosShell020 (BUG_26: OsCmdKeyShift 前导空格路径野指针 free,
 *     每轮 ResLeak; 问题 20261115_090500/#159)
 *   - ItLosShell017           (BUG_27: log -path fd 泄漏(含 OsLkLoggerInit memset 同族),
 *     问题 20261126_220609_1/#178 + 220609_2/#179, 兼 #182 挂载段)
 *   - ItPosixTime040          (BUG_28: timer_gettime/getoverrun 无句柄校验野指针读,
 *     问题 20261126_220609_3/#180)
 *   - TestFsLfsRamFullDiskOps/TestFsVfsFileOps/TestFsVfsNullOps/testYaffsClosedirTwice
 *                           (BUG_29: close/closedir 错误路径不归还 mRefs/g_dirNum,
 *     ENFILE 级联; 问题 20261126_220609_4/#181)
 *   - TestFsMountAlreadyMounted/TestFsVfsMountUmount
 *                           (BUG_30: 重复挂载误报 EINVAL + r2+ 幂等级联,
 *     问题 20261126_220609_5/#182)
 *   - TestFsVfsUmount2Force   (BUG_31: umount2(MNT_FORCE) fd 槽僵尸化长稳必挂,
 *     问题 20261126_220609_6/#183)
 *   - TestFsLfsRamDiskPartition/MountFormatFallback/MountCorrupt/MountFail/
 *     Exhaustion/DirSplit/Relocate/WriteFail/FormatOps/RdonlyMount/RenameCrossDir/
 *     MkdirInSplitDir/AppendRewrite/VerifyFail/ReadFailScan/MountCfgMismatch
 *                           (BUG_33: lfs_adapter 全局 g_partitionCfg/g_lfsDevice
 *     多挂载点互踩, 循环 r2+ 全局污染恒 160 fail, 问题 20261128_202533/#186)
 *   - TestFsLfsRamUmountRoot  (BUG_35: hi3322 板级 g_ramLfsMounted 标志说谎不回挂,
 *     循环 r2+ FS 大族全灭, 仅 hi3322 隔离; qemu 由 testsuites 强符号回挂补全,
 *     问题 20261130_113900/#190)
 *   - ItLosTrace047           (BUG_36: 上游 los_trace.c/shcmd.c trace 命令同键
 *     双注册; 本仓已消解置 1 常跑看护, 纯上游基座因宏缺失隔离; 问题 20261207_170318)
 *   - ItLosMux002/003/004/005 (BUG_37: LOS_MuxDelete/Pend/Post 校验前 LOS_TRACE
 *     解引用未初始化 owner(OsMuxInit 不清零池), 边界句柄 LIMIT-1 触发野指针
 *     崩溃; ws63/hi3322 双板复现, qemu 因内存清零侥幸绿; 问题 20261207_173751)
 *   - ItLosTrace008/049/053   (BUG_38: 合并上游 67ba7a86 后 idle 不休眠(wfi 立即
 *     返回), IDLE_SLEEP/WAKE 帧对 µs 级连发洪泛 trace 窗口挤出叙事帧;
 *     ws63+hi3322 双板隔离; 问题 20261207_181241)
 *   - ItLosTrace010/042/045   (BUG_38 同根因, 双板隔离; 20261211 注入通道修复后
 *     dump 实证 ws63 红因=IDLE 洪泛挤出叙事帧而非 0009, 归因修正并统一双板;
 *     问题 20261207_181241)
 */

#ifndef _BUG_ISOLATE_H
#define _BUG_ISOLATE_H

/*
 * ==================== 隔离用例 BUG 注释规范 ====================
 * 被隔离的用例（宏=0 期间）是正常的测试用例源文件，按正常用例命名
 * （文件名 It_los_<模块>_<编号>.c / it_<接口描述>_fuzz.c，用例函数名
 * It<模块><接口>），仅在 bug_isolate.h 留一个宏开关。
 * 用例文件头必须按以下字段写注释（字段顺序固定，全部必填除【关联】）：
 *
 *   【现象】    触发条件 + 观察到的错误行为（崩溃类型/错误码/复现单板）
 *   【根因】    缺陷代码位置(文件:函数) + 出错机理（缺失的校验/错误的逻辑）
 *   【修复方向】期望的正确行为（应返回的错误码/应增加的校验）
 *   【恢复方法】修复后把 bug_isolate.h 中对应宏置 1，用例恢复注册执行，
 *               作为回归看护用例常跑
 *   【关联】    (可选) 缺陷单号 / 同源隔离项
 *
 * 宏开关语义：
 *   0 = 缺陷未修复: 用例不注册不执行, 基线保持全绿
 *   1 = 缺陷已修复: 用例恢复执行, 作为回归看护常跑
 * ==============================================================
 */

/* ==================== 功能用例隔离宏(每用例一个) ==================== */
#define CMSIS_BUG_01_KERNELINIT_GUARD   1 /* ItLosTestCmsisKernel008: osKernelInitialize Running
                                           * 态重入 guard 失效(BUG_01, 仅 qemu/ARM; 与 FUZZ_BUG_S11 同源)。
                                           * 隔离点在 cmsis_func_test.c 注册处: 外层 !LOSCFG_ARCH_ARM,
                                           * 内层本宏守卫单独一行(纯两层嵌套), 非 ARM 修复后置 1 恢复 */
#define KERNEL_BUG_09_LMS_ERRINFO_NULL  0 /* ItLosLms039: LMS OsLmsGetErrorInfo 池外报告地址
                                           * 空指针解引用(BUG_09, 问题 #50); 隔离点在
                                           * It_los_lms.c 聚合注册点, 置 1 恢复调用 */
#define KERNEL_BUG_10_LMS_ADDPOOL_DEADNODE 0 /* ItLosLms040: LMS LOS_LmsAddCheckPool 小池 realSize
                                               * 归零仍注册 poolSize=0 死节点占用池表槽位
                                               * (BUG_10, 问题 #51); 用例断言修复后契约,
                                               * 修复前置 1 将失败; 隔离点在 It_los_lms.c
                                               * 聚合注册点 */
#define KERNEL_BUG_11_PM_TICKTIMER_ASSERT  0 /* ItLosPm005: qemu(TICKLESS_GLOBAL)下 OsPmTickTimerStop
                                               * 的 LOS_ASSERT(expireTime > currTime) 时序竞态挂死
                                               * (BUG_11): 最近到期点落进关中断窗口即触发
                                               * (欠账 1~2K cycles), 全量+双板并行负载 9/11 命中,
                                               * 单跑相位敏感不现; 隔离点在 It_los_pm.c 聚合注册点,
                                               * 仅 tickless 板隔离, ws63(周期 tick)构造上不可触发
                                               * 照常执行; 修复后置 1 恢复 */

#define KERNEL_BUG_14_DYNLOAD_SHN_COMMON 0 /* ItLosDynload016(!1194 dynload 新模块): 加载含 SHN_COMMON
                                            * 符号的 ET_REL 对象越界崩溃。【现象】LOS_MemLoad 加载带
                                            * COMMON 符号(gcc -fcommon 未初始化全局变量)的 .o 时板级
                                            * Load access fault 复位(mepc=LD_ElfSymTypeGet, a3=0xfff2=
                                            * SHN_COMMON, mtval=0xcf3f10 野指针)。【根因】los_ld_commlib.c:72
                                            * LD_ElfSymTypeGet 仅特判 SHN_ABS, 对 SHN_COMMON/SHN_UNDEF 等
                                            * 保留索引(>=0xff00)直接 scnHdrTbl+stShndx 越界索引(0xfff2*40
                                            * ≈6.5MB 偏移), 无错误码路径。【修复方向】保留索引统一处理:
                                            * COMMON 按 BSS 分配(配合 elflib.c LD_SHN_COMMON 分支)或返回
                                            * LD_SYM_UNDF。【恢复方法】修复后置 1, ItLosDynload016 以
                                            * "加载成功+common_inc 可用"为回归验收; 隔离点在 It_los_dynload.c
                                            * 聚合注册点; 关联 MAINTEST_1194/问题记录/20261020_002000 */

#define KERNEL_BUG_15_DYNLOAD_PCREL_LO12 0 /* ItLosDynload017(!1194 dynload 新模块): PCREL_LO12 重定位
                                            * 低 12 位计算系统性错误。【现象】加载含 PCREL_HI20+LO12_I/S
                                            * 重定位对的 ET_REL 对象后, pcrel 取址/存储结果页内偏移
                                            * (013 轮7 实测 pcrel_get_target()=0xa74354 != &g_rel_target,
                                            * pcrel_store 写错地址)。【根因】arch/risc-v/common/dynload.c
                                            * ELF_RiscvPcrelLow12IReloc/Low12SReloc 直接
                                            * offset=symAddr+addend-position; PCREL_LO12 的 sym 是 AUIPC
                                            * 处局部标签(.L1^B1, 值=AUIPC 地址), 按 RISC-V psABI 应回溯
                                            * 该 AUIPC 处 PCREL_HI20 条目的目标符号与 offset 取低 12 位;
                                            * 现实现得到 offset=标签地址-本指令地址(如 -4), lo12 全错,
                                            * 高 20 位正确故偏差仅在页内。【修复方向】PCREL_LO12 处理器
                                            * 按规范实现: 取 sym(AUIPC 标签)处 PCREL_HI20 条目的
                                            * (目标符号+addend-AUIPC地址) 低 12 位。【恢复方法】修复后
                                            * 置 1, ItLosDynload017 以"取址==目标地址/存储写到目标"为
                                            * 回归验收; 隔离点在 It_los_dynload.c 聚合注册点;
                                            * 关联 MAINTEST_1194/问题记录/20261020_002100 */

#define KERNEL_BUG_16_DYNLOAD_REL_REFCNT 0 /* ItLosDynload018(!1194 dynload 新模块): ET_REL 同名二次
                                            * 加载不递增引用计数。【现象】LOS_MemLoad/LOS_ObjLoad 同名
                                            * 二次加载返回原句柄但 refCnt 不加, 卸载一次即真正释放,
                                            * 另一持有者句柄悬空(013 轮12 实测: 二次加载后 unload 一次,
                                            * LOS_FindSymByName(handle) 返回 NULL)。【根因】los_ld_elflib.c
                                            * LOS_ObjLoadInternal taken 分支直接 goto LOS_END 返回, 无
                                            * refCnt++(对照 ET_SO 路径 dllib taken 分支有 RefCntInc,
                                            * 行为不对称)。【修复方向】taken+IS_LOADED 分支 refCnt 递增后
                                            * 返回。【恢复方法】修复后置 1, ItLosDynload018 以"卸载一次后
                                            * 句柄仍可查符号"为回归验收; 隔离点在 It_los_dynload.c 聚合
                                            * 注册点; 关联 MAINTEST_1194/问题记录/20261020_002200 */

/* ==================== fuzz 探针隔离宏(每用例一个) ====================
 * 探针为 sample/fuzz 各模块目录下的正常用例文件 it_<接口描述>_fuzz.c,
 * 用例文件头注释含完整根因分析; 语义同上(0=隔离/1=恢复)。 */
#define FUZZ_BUG_S01_CMSIS_SEMWILD       0 /* osSemaphoreAcquire 野 id: 适配层无 CB 校验直接解引用 */
#define FUZZ_BUG_S04_LOSMEM_DBLFREE      0 /* LOS_MemFree 二次释放: 完整性检查 LOS_PANIC 而非错误码 */
#define FUZZ_BUG_S05_LOSMEM_WILDPOOL     0 /* LOS_MemAlloc 野 pool: 无池头校验, 链表行走访问异常 */
#define FUZZ_BUG_S06_OSEVFLAG_DBLDEL     0 /* osEventFlagsDelete 二次删除: 已销毁链表判空缺失; 同源: LOS_TaskDelete
                                             * 删除延时态任务挂起(问题13, ItLosTick014 随本宏隔离, 置 1 时一并恢复) */
#define FUZZ_BUG_S07_OSSEM_DBLDEL        0 /* osSemaphoreDelete 二次删除: 已回收 CB 未失效校验 */
#define FUZZ_BUG_S08_OSMUX_ACQ_AFTER_DEL 0 /* osMutexAcquire 于 delete 后: 已回收 CB 未失效校验 */
#define FUZZ_BUG_S09_OSMQ_GET_AFTER_DEL  0 /* osMessageQueueGet 于 delete 后: 已回收 CB 未失效校验 */
#define FUZZ_BUG_S10_OSTHR_DBLTERM       0 /* osThreadTerminate 已终止线程: TCB 回收后无状态校验 */
#define FUZZ_BUG_S11_OSKERNEL_REINIT     0 /* osKernelInitialize Running 态重入(与 BUG_01 同源) */
#define FUZZ_BUG_S13_CLEANUP_NONTASK     0 /* pthread_cleanup_push 于非 pthread 任务: 野指针崩溃(问题39) */
#define FUZZ_BUG_S14_HWI_DEL_SYSTEM      0 /* LOS_HwiDelete 可删系统在用中断: tick 被删看门狗复位(问题40) */

/* ==================== resleak 批次(20261023) 资源泄漏缺陷隔离宏 ====================
 * 7 个商用代码资源泄漏缺陷的暴露用例(每条断言修复后契约, 修复前=红灯):
 * 宏=0 期间不注册不执行, 基线保持全绿; 修复后置 1 恢复作为回归看护常跑。
 * qemu 全量取证(20261024, logs/qemu_test_20261024_112643.log 等): BUG_17/18/
 * 19/20/21/22 六条红灯实锤([Failed]+[ResLeak] 佐证), BUG_23 在 qemu 结构性
 * 不可达(SWTMR_IN_ISR 形态, 见宏注释), 待环形形态板验证。
 * 问题详情见 批次目录 resleak_test_design/resleak_MR_NONE_20261023_2130/问题记录/。 */
#define POSIX_BUG_20_PTHREAD_CANCEL_KEY_LEAK 0 /* ItPosixPthread044: 异步取消线程
                                                 * DoPthreadCancel(pthread.c:449-453)不释放
                                                 * TSD key 数组(512B)且跳过析构器(仅
                                                 * pthread_exit 路径回收); 连带发现: joinable
                                                 * 线程被硬杀后遗留不可 join 的 ZOMBIE 任务;
                                                 * 隔离点在 It_posix_pthread.c 聚合注册点 */
#define KERNEL_BUG_21_PM_LOCKCNT_FULL_LEAK 0 /* ItLosPm007: PM 唤醒锁全局计数打满后新名字
                                               * 请求, OsPmLockRequest(los_pm.c:594-617)节点
                                               * 先插链表后查容量, 失败不回滚 -> 节点永久
                                               * 滞留; 隔离点在 It_los_pm.c 聚合注册点 */
#define KERNEL_BUG_23_SWTMR_EXPIRYLIST_LEAK 0 /* ItLosSwtmr124: 同 tick 到期数超过
                                               * expiryList 容量时 ONCE 定时器被丢弃置
                                               * DELETING(los_swtmr.c:410-418+:219), 无人
                                               * 回收且不可再删, 槽位永久泄漏。仅 swtmr
                                               * 任务形态板可触发(qemu 配置
                                               * LOSCFG_BASE_CORE_SWTMR_IN_ISR=1, 环形队列
                                               * 分支编译出局, 结构性不可达); 注册点在
                                               * It_los_swtmr.c, 外层加
                                               * !LOSCFG_BASE_CORE_SWTMR_IN_ISR 板级条件 */
#define KERNEL_BUG_24_SLAB_STAT_BLIND      0 /* ItLosMem333(红灯暴露用例): OsSlabStatisticsGet
                                               * (los_slabmem.c:505) extern 声明并完整实现(5 字段:
                                               * totalSize/usedSize/freeSize/allocCount/freeCount)却全仓
                                               * 零调用(孤儿)——slab 内部泄漏不可观测。分配 4 个 36B
                                               * 不释放(真实泄漏)后 LOS_MemTotalUsedGet delta=0(公共
                                               * API 看不到), OsSlabStatisticsGet usedSize +272(孤儿函数
                                               * 能报数但无公共调用方) -> 红灯(公共 API 应反映 slab 用量
                                               * 变化, 修复前 delta=0)。LOS_MemTotalUsedGet 不合并 slab
                                               * =设计如此(slab 大块已计入, 合并重复计算); 孤儿=问题
                                               * (extern+完整实现+零 consumer)。修复: 提供公共 API 暴露
                                               * slab usedSize 或删除孤儿函数。仅 slab 板注册(qemu 无
                                               * slab 不注册)。 */
#define KERNEL_BUG_25_MEMFREE_WILD_DEREF  0 /* ItLosMem013(tip 32f62cb9 同步后新增回归):
                                              * 【现象】LOS_MemFree(g_memPool, p0±16) 非法节点鲁棒性用例触发
                                               * Data Abort: ELR 0x7410FA90, ESR 0x96000005(L2 translation
                                               * fault READ), FAR 0x9EC6B544(野指针) → 异常 dump →
                                               * ExcSlavePoweroff → CPU_OFF 整套件终止(rk3568_m_testsuits,
                                               * 2026-11-02 实测; 单用例白名单复跑 PASS——堆状态相关,
                                               * 全序列上下文确定性复现);
                                               * 2026-11-07 FN 功能模块宏关联镜像(非插桩)再次确定性复现:
                                               * ELR 0x7410F948(OsMemFreeNode), ESR 0x96000005, FAR
                                               * 0x9EC69544, ItLosMem012 通过后即崩, 同镜像两轮复现
                                               * (问题 20261107_0115);
                                               * 【根因】bestfit free 路径对"节点头落在用户数据区"的伪
                                               * 节点先解引用后校验(kernel/base/mem/bestfit/los_memory.c
                                               * OsMemFreeNode/OsMemListDelete free 分支; 基线 bench_wip
                                               * 同用例全绿——布局敏感窗口);
                                               * 【修复方向】free 入口先做 magic/对齐/范围校验再走链,
                                               * 伪节点应返回 LOS_NOK;
                                               * 【恢复方法】修复后宏置 1, 用例恢复注册作为回归看护常跑
                                                * (双看护: ItLosMem013 契约用例 + ItLosMem334 伪节点
                                                * 手工构造的确定性复刻用例, 不依赖堆残留)。 */

/* ==================== loop-fix 168h 长稳隔离宏(20261128, 8 条商用缺陷入册后隔离) ==================== */
/* 取值语义同上: 0 = 缺陷未修复(隔离, 不注册不执行, 基线全绿); 1 = 修复后恢复回归。 */

#define KERNEL_BUG_26_SHCMD_KEYSHIFT_WILDFREE 0 /* ItLosShell007/ItLosShell020: OsCmdKeyShift
                                                 * 压缩结果带前导空格时 output++ 后两处
                                                 * LOS_MemFree 释放块内偏移+1 野指针, TLSF/bestfit
                                                 * 对齐门静默拒绝 -> 块永不归还(每轮 +36B/+28B
                                                 * ResLeak)(BUG_26, 问题 20261115_090500/#159)。
                                                 * 隔离点 It_los_shell.c 聚合注册点两处 */
#define KERNEL_BUG_27_SHELL_LOGFD_LEAK 0       /* ItLosShell017: shell log -path 重复设置
                                                 * OsLkLogFileSet 新 fd 直接覆盖 g_logger.fd +
                                                 * OsLkLoggerInit 纯 memset 抹 fd, 两条丢弃路径
                                                 * 均孤儿化 VFS fd 槽与 lfs_file_t(qemu 每轮
                                                 * +408B)(BUG_27, 问题 20261126_220609_1/#178 与
                                                 * 20261126_220609_2/#179 同族; 多实例挂载段另
                                                 * 关联 20261126_220609_5/#182)。
                                                 * 隔离点 It_los_shell.c 聚合注册点 */
#define POSIX_BUG_28_TIMER_GET_NOVALID 0       /* ItPosixTime040: POSIX timer_gettime/
                                                 * timer_getoverrun 拿用户句柄不经校验直接
                                                 * OS_SWT_FROM_SWTID 取模落槽, 越界句柄静默
                                                 * 别名到池内槽, 野指针读他人定时器(应
                                                 * EINVAL); hi3322/WS63 偶发 Failed@111
                                                 * (BUG_28, 问题 20261126_220609_3/#180)。
                                                 * 隔离点 It_posix_time.c 聚合注册点 */
#define POSIX_BUG_29_CLOSE_ERRPATH_LEAK 1      /* TestFsLfsRamFullDiskOps/TestFsVfsFileOps/
                                                 * TestFsVfsNullOps/testYaffsClosedirTwice:
                                                 * 失败的 close 不减挂载点引用 mRefs, 失败/
                                                 * 二次 closedir 不归还 mRefs 与 g_dirNum 配额
                                                 * -> 挂载点泄漏 + opendir 上限(10)耗尽 r3 起
                                                 * ENFILE 级联(每轮 +852B)(BUG_29, 问题
                                                 * 20261126_220609_4/#181)。
                                                 * 隔离点 posix_fs_lfsram_test.c/
                                                 * posix_fs_vfs_test.c/posix_fs_yaffs_test.c
                                                 * 套件注册行 */
#define POSIX_BUG_30_MOUNT_EBUSY_SEMANTICS 1   /* TestFsMountAlreadyMounted/TestFsVfsMountUmount/
                                                * TestFsVfsUmountNullOp:
                                                 * ①重复挂载误报 EINVAL(POSIX 规定 EBUSY),
                                                 * VfsMountPointInit 将重复挂载与目标嵌套混报:
                                                 * 两版 VfsMpFind(含 RECURSIVE)匹配到挂载点
                                                 * 时 *pathInMp 均置为 path(恒非 NULL), 223 行
                                                 * mp!=NULL&&pathInMp!=NULL 误把"精确匹配已
                                                 * 挂载"判为"嵌套挂载"→EINVAL
                                                 * ②r2+ 挂载幂等断言级联失败(mRefs 泄漏所致
                                                 * EBUSY 撞击, 与 BUG_29 同源级联)
                                                 * ③(2026-11-28 补录)第三暴露点 UmountNullOp:
                                                 * r1 自挂 /vfsN(umount op=NULL 卸不掉残留),
                                                 * r2+ 重复 mount 命中同分支, Errline 1121
                                                 * errno=0x16(此前被 lfsram 雪崩淹没)
                                                 * (BUG_30, 问题 20261126_220609_5/#182)。
                                                 * 隔离点 posix_fs_mount_test.c/
                                                 * posix_fs_vfs_test.c 套件注册行 */
#define POSIX_BUG_31_UMOUNT2_FD_ZOMBIE 1       /* TestFsVfsUmount2Force: umount2(MNT_FORCE) 对
                                                 * 挂载点上仍打开文件仅 fs 级强关, VFS fd 槽
                                                 * 僵尸化(不归还 VfsFilePut/mRefs/fullPath),
                                                 * 每轮恒泄 1 槽(约 250 轮 EMFILE, 长稳必挂;
                                                 * 该用例 r2+ 亦有 EBUSY 幂等断言, 关联
                                                 * BUG_30)(BUG_31, 问题 20261126_220609_6/#183)。
                                                 * 隔离点 posix_fs_vfs_test.c 套件注册行 */
#define KERNEL_BUG_32_SHELL_CDROOT_CWD 1       /* ItLosShell011/ItLosShell012: ①cd 回根
                                                 * opendir("/") 无挂载点匹配恒 ENOENT, 被判
                                                 * "目录不存在"回 -1, cwd 永远切不回根;
                                                 * ②Shell012 在坏 cwd 上 ls, stat 读出乱
                                                 * size(实测 f1.txt 写 5B 显示 1375776768)+
                                                 * NO_WORKING_DIR, strncpy_s 写野指针
                                                 * Store fault 崩板(mtval=0x144, task
                                                 * IT_TST_INI)。最初仅 hi3322 崩板暴露
                                                 * (CHIP_HI3322 实证); 2026-11-28 qemu
                                                 * 隔离宏版 r2 实证同款(011 Errline 174
                                                 * rmdir 断言连坐/012 Errline 60), 凡注册
                                                 * 并执行 Shell012 的 littlefs 板必暴露;
                                                 * WS63 无 littlefs 不注册 Shell012,
                                                 * 结构性免疫照常执行不受影响。隔离点条件
                                                 * 从 CHIP_HI3322 扩围为 LOSCFG_FS_LITTLEFS
                                                 * (BUG_32, 问题 20261128_195300/#185)。
                                                 * 隔离点 It_los_shell.c 聚合注册点两处 */
#define POSIX_BUG_33_LFS_MULTIVOL_GLOBALCFG 1 /* TestFsLfsRamDiskPartition 等 16 例:
                                                * fs/littlefs/lfs_adapter.c 用全局单例
                                                * 承载挂载状态——g_partitionCfg(块 IO
                                                * 回调)被后一次挂载静默覆写, g_lfsDevice
                                                * 被 LfsConfigAdapter 重置后只认设备表
                                                * 链头(新注册设备头插变链头), 使已有
                                                * /littlefs 挂载点的块 IO 打到别的设备/
                                                * 错误地址(数据错位 LFS_ERR_CORRUPT)。
                                                * 本套件经对外接口注册 flash9/flash8 +
                                                * 以 data=&cfg 挂载 /lfsram 系卷(第二个
                                                * littlefs 挂载点), 循环 r1 污染全局后
                                                * r2 起所有早于本套件的文件用例连坐
                                                * (stdio×4族/FtellFseek/Hpl031/Shell013,
                                                * r2/r3 恒 160 fail 实证; r1 尾部为
                                                * CMSIS 域无 fs IO 故全绿)。上游 c005667e
                                                * 仅吸收 g_lfsDevice 重置(残缺修复),
                                                * 完整方案(每挂载点私有 LfsPartCfg 存
                                                * lfs_config.context, 多挂载点互不干扰,
                                                * 2026-11-25 loop-fix 系列)未合入。
                                                * 本族 16 例轮 1 自身全绿, 隔离原因系
                                                * 副作用触发该商用缺陷; UmountRoot(仅
                                                * umount TEST_ROOT)/MkconsistentGc(裸调
                                                * lfs_* API)不隔离; FullDiskOps 亦属本
                                                * 污染族但已由 BUG_29 守卫。WS63 无
                                                * littlefs 不编本套件不受影响(BUG_33,
                                                * 问题 20261128_202533/#186)。
                                                * 隔离点 posix_fs_lfsram_test.c 套件
                                                * 注册行 */
#define POSIX_BUG_35_BOARD_RAM_LFS_MOUNTFLAG 0 /* TestFsLfsRamUmountRoot(LfsRamUmountRoot) 1 例:
                                                * hi3322 板级 ram_lfs_backend.c 的
                                                * TestFsVolumeEnsure 用静态标志
                                                * g_ramLfsMounted 短路(96 行), 不跟踪
                                                * 真实挂载态: 本用例直接 umount("/littlefs")
                                                * 后标志仍为 1"说谎", Ensure 返 0 却不
                                                * 回挂 → 循环 r2+ 起依赖该卷的 stdio/fs/
                                                * shell/dynload 大族全灭。仅 hi3322 暴露
                                                * (板级强符号缺陷, 测试侧无法覆盖);
                                                * qemu 同路径由 testsuites/src/
                                                * test_common.c(qemu 分支)强符号(stat 探测
                                                * 真实回挂)补全, 用例照常执行; WS63 无
                                                * littlefs 不编本套件。隔离后 /littlefs
                                                * 跨轮保持挂载, FS 大族基线全绿。
                                                * 商用修复方向: Ensure/Release 以 stat
                                                * 真实挂载态为准(2026-11-25 工作树修复
                                                * 已按纪律还原, 未合入上游)。修复后把
                                                * 本宏置 1 恢复用例(仅 hi3322 分支)
                                                * (BUG_35, 问题 20261130_113900/#190)。
                                                * 隔离点 posix_fs_lfsram_test.c 套件
                                                * 注册行, 按 CHIP_HI3322 条件化 */
#endif /* _BUG_ISOLATE_H */

/* [20261130 合并冲突消解] 上游 !1298(smp_3516_fixes_20261113) 已合入：本分支原
 * KERNEL_BUG_17/18/20 三个隔离宏（SMP spin 布局崩溃/Atomic64 丢失/!1298 依赖
 * 隔离）随上游修复落地一并移除，跟随上游（上游同步引入 It_smp_los_spin_001~007、
 * It_smp_los_hwi_bound_01/err_02、It_smp_los_task_err_02/atomic_004 等用例常跑）。
 * KERNEL_BUG_26（trace tick 过滤失效）仍 OPEN，保留。 */

/* ------------------------------------------------------------------------- *
 * KERNEL_BUG_26: trace 默认 hwi 过滤名单 tick 失效（PR1290 场景批次发现）
 * 【现象】qemu(arm_mps2_an386) 上 mask 含 HWI 的 trace 窗口被 SysTick 的
 *   HWI_RESPONSE_IN/OUT 帧（identity=15, vector 槽号）灌入——172 窗口 40+ tick
 *   帧把 SWtmr 全链叙事帧挤出窗口（环绕），实测 dump 实证（qemu_test
 *   20261126_213741）；默认过滤名单未按契约滤除 tick。
 * 【根因】los_trace.c:93 OsTraceHwiFilter 比较 hwiNum==OS_TICK_INT_NUM，
 *   但 los_trace.c 翻译单元只 include los_config.h（其 TRACE 守卫内兜底
 *   OS_TICK_INT_NUM=0xff，los_config.h:641-646），板级真实值 15 定义在
 *   device/.../asm/interrupt_config.h（#undef 后重定义 15）——该头未被
 *   los_trace.c 的包含链触达 → 过滤比较用 0xff，tick(15) 穿透。
 * 【修复方向】los_trace.c 的 TU 应见到板级 OS_TICK_INT_NUM=15（如在
 *   los_trace_pri.h 包含链引入 asm/interrupt_config.h），tick 的 IN/OUT
 *   帧按契约被默认名单滤除。
 * 【修复落地】PR1372(e68f4521) 按"修复方向"原样落地：los_trace.c 包含链前置
 *   asm/interrupt_config.h 板契约头（qemu=15/ws63=26/riscv_virt=7 本轮补齐）。
 * 【恢复方法】修复已合入（20261130 PR1372 同步）→ 宏置 1，ItLosTrace039/040/042
 *   （原 172/173/175，20261130 重编号）恢复注册常跑作回归看护
 *   （三用例断言含 tick 零噪声帧的产品契约）。
 * 【关联】批次问题记录 20261126_0001（trace_PR1290_场景编码批次）→ 重记录 20261130_0002。
 * ------------------------------------------------------------------------- */
#define KERNEL_BUG_26_TRACE_HWI_TICK_FILTER_INEFFECTIVE  1

/* ------------------------------------------------------------------------- *
 * KERNEL_BUG_36: trace shell 命令同键双重注册（上游缺陷，本仓已消解）
 * 【现象】纯上游基座（evolve 67ba7a86 系）构建 qemu_mini_system_demo 时
 *   los_trace.c:581-585 与 shell/src/base/shcmd.c:119-123 两处同键
 *   SHELLCMD_ENTRY 并存，每键注册 2 次，ItLosTrace047 hitCnt==2 红灯
 *   （20261207 MR 分支 qemu_test_20261207_164732 实证，Errline:86 RetCode:0x2）。
 * 【本仓消解】20261130 合并裁决：保留 shcmd.c 注册、移除 los_trace.c 本处
 *   注册（与上游零分叉），故本仓基线 047 绿 → 宏置 1 常跑看护。
 * 【上游修复方向】los_trace.c 删除本套 5 条 SHELLCMD_ENTRY（以 shcmd.c 为
 *   唯一注册点）；修复合入上游前，纯上游基座上 047 置 0 隔离
 *   （20261214 MR 基座 qemu 实证 hitCnt==2 红灯，Errline:95 RetCode:0x2）。
 * 【恢复方法】上游修复合入后，在 bug_isolate.h 置 1（本仓已置 1 常跑）。
 * 【关联】问题记录 20261207_170318。
 * ------------------------------------------------------------------------- */
#define KERNEL_BUG_36_TRACE_SHELLCMD_DUP_REG 0

/* ------------------------------------------------------------------------- *
 * KERNEL_BUG_37: LOS_MuxDelete/Pend/Post 校验前 LOS_TRACE 解引用未初始化 owner
 * 【现象】LOSCFG_KERNEL_TRACE=y 时对"合法索引但从未创建"的互斥锁句柄
 *   （LOSCFG_BASE_IPC_MUX_LIMIT-1）调 LOS_MuxDelete/Pend/Post，野指针
 *   崩溃：ws63 Load access fault（mepc=LOS_MuxDelete, faultAddr=0x8b879a15
 *   =owner+0x38）、hi3322 Load address misaligned（faultAddr=0x5b3eab19
 *   =owner+0x38），双板均在 ItLosMux001 通过后于 ItLosMux002 首次
 *   Delete(LIMIT-1) 即崩（20261207 ws63_capture_20261207_172250 /
 *   hi3322_capture_20261207_172341，崩溃前 307/310 过 0 失败）。
 *   合并上游 67ba7a86（2026-12-07）后内存布局改变、池内垃圾非空而暴露；
 *   11-27/11-30 全量曾全过（垃圾恰为 NULL 的侥幸）；qemu 四板因 RAM
 *   初始清零全绿（owner 恒读 NULL）——缺陷早已潜伏，非本仓引入。
 * 【根因】kernel/base/los_mux.c: OsMuxInit() 用 LOS_MemAlloc 原始内存
 *   建池，仅初始化 muxId/muxStat，不清零 owner；LOS_MuxDelete(:170)/
 *   LOS_MuxPend(:326)/LOS_MuxPost(:443) 的 LOS_TRACE 参数在
 *   OsMuxStateVerify/OsMuxParaCheck 之前求值 owner->taskId，未创建项
 *   owner=堆垃圾非 NULL 即解引用。API 契约应为返回 LOS_ERRNO_MUX_INVALID。
 * 【修复方向】二选一（或并用）：① OsMuxInit 建池时清零 owner（或
 *   memset 全池）；② LOS_TRACE 移到状态校验之后。修复后 002/003/004/005
 *   的既有断言（LOS_ERRNO_MUX_INVALID）即为契约，直接通过。
 * 【恢复方法】修复后把 bug_isolate.h 中 KERNEL_BUG_37_MUX_TRACE_OWNER_DEREF
 *   置 1，恢复 ItLosMux002/003/004/005（聚合注册点隔离, It_los_mux.c）。
 * 【关联】问题记录 20261207_173751。
 * ------------------------------------------------------------------------- */
#define KERNEL_BUG_37_MUX_TRACE_OWNER_DEREF 0

/* ------------------------------------------------------------------------- *
 * KERNEL_BUG_38: idle 不休眠——wfi 立即返回, IDLE 帧对 µs 级连发洪泛 trace 窗口
 * 【现象】合并上游 67ba7a86(2026-12-07)后 WS63/HI3322 双板 OsIdleTask 的
 *   ArchEnterSleep()(wfi) 立即返回(hi3322 实测 SLEEP→WAKE 71-82 cycles≈2.5µs,
 *   ws63 同时间戳 0 间隔; 12-01 合并前同用例 IDLE 帧间隔≈800ms), idle 全速
 *   空转, TASK_IDLE_SLEEP(0x4a)/WAKE(0x4b) 对持续灌入 2048B trace 离线窗
 *   (~21 帧), 挤出/漂移叙事帧: 008 延时切出链找不到(-1)、049 注入帧全被
 *   覆盖(taskDelayCnt=0 而窗满)、053 三次快照漂移(i=0x14/0x15)、010 轮转帧
 *   rotCnt<4、042 窗二 TASK 帧计数=0、045 HWI 链帧找不到(掩码含 TASK 位,
 *   IDLE 对入窗)。qemu/qemu_riscv wfi 正常睡、用例全绿——平台级回归非测试
 *   码缺陷(12-01 双板同内容全过实证, 断言窗口静默契约正确)。
 * 【根因】合并后中断环境变化(某源持续 pending 使 wfi 即刻唤醒), 待上游/板级
 *   真机读 PLIC pending 定位; wfi 实现未变(合并仅把 arch/risc-v los_timer.c
 *   的 ArchEnterSleep 移到 los_sleep.c, 指令相同)。
 * 【修复方向】消除合并引入的持续 pending 中断源, 使 wfi 恢复正常休眠; 修复
 *   后 6 例既有断言即为契约直接通过(hi3322 12-01 同内容实证)。
 * 【恢复方法】修复后把 bug_isolate.h 中 KERNEL_BUG_38_TRACE_IDLE_FLOOD 置 1
 *   恢复: 六例(008/010/042/045/049/053)于双板; ws63 注入通道已修复(20261211,
 *   TestHwiTrigger TIMER1 通道+handler 清 EOI), 恢复后红灯即洪泛残留纯净信号。
 * 【关联】问题记录 20261207_181241。
 * ------------------------------------------------------------------------- */
#define KERNEL_BUG_38_TRACE_IDLE_FLOOD 0
