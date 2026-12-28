# LiteOS-M 内核升级指南（6.1 → 7.1）

本文档描述将 liteos_m 内核从 **OpenHarmony 6.1**（下称 6.1）升级到 **OpenHarmony 7.1**（下称 7.1）所需的改动，适用于所有基于 6.1 内核开发的产品。本文仅说明升级后需要修改的内容；7.1 新增的功能及其选型见《release-notes-7.1.md》。

- 代码基线：6.1 = OpenHarmony 6.1 的 `kernel_liteos_m` 仓；7.1 = OpenHarmony 7.1 的 `kernel_liteos_m` 仓。
- 适用范围：`kernel/liteos_m` 仓及其板级适配；各 SDK 内自带的独立内核副本不在本文范围内。
- 读者：基于 6.1 内核开发 liteos_m 产品的应用开发者与板级/系统维护者。

需要修改的内容集中在以下两处，其余子系统（文件系统、网络、shell、libc）无需改动：

- **接口**：接口头文件的位置有变化；另有 5 处接口写法已废弃，由替代接口取代，建议改用替代接口。详见 §2。
- **配置**：配置项的定义位置从 `target_config.h` 变化为 Kconfig。详见 §3。

直接使用内核内部结构体或内部接口的代码升级后会报错，处理方法见 §4。

---

## 1. 代码准备

7.1 代码请通过 OpenHarmony 官方发布渠道获取。编译命令与 6.1 相同：

```bash
hb set -p qemu_mini_system_demo@ohemu
hb build
# 产物：out/arm_mps2_an386/qemu_mini_system_demo/OHOS_Image
```

## 2. 接口

7.1 的对外接口只增不删，与 6.1 的差异分为以下三类：

1. **接口头文件的位置变化**。内核接口头文件统一归拢到 `kernel/include` 目录，编译时通过 `-I` 添加该目录；兼容接口、POSIX 和 libc 的头文件从 `kal/` 目录迁移到各自的目录。详见 §2.1。
2. **部分接口的写法变化**。任务、队列、软件定时器、cpup、C++ 初始化共 5 处接口写法已废弃，由替代接口取代，建议改用替代接口。详见 §2.2。
3. **旧写法的保留规则**。已废弃的写法由 `OBSOLETE_API` 保留，默认仍可编译，保留期限见 §2.3。

### 2.1 头文件位置变更

**（1）内核接口头文件统一归拢到 `kernel/include` 目录。**

6.1 的内核接口头文件分布在 `kernel/include`、`arch/include`、`utils`、`components/cppsupport` 四个目录。7.1 将后三个目录中的公共头文件全部移入 `kernel/include`，见下表。

| 6.1 目录 | 7.1 目录 | 头文件 |
|---|---|---|
| `arch/include` | `kernel/include` | `los_arch.h`、`los_atomic.h`、`los_context.h`、`los_interrupt.h`、`los_mpu.h`、`los_timer.h` |
| `utils` | `kernel/include` | `los_compiler.h`、`los_debug.h`、`los_error.h`、`los_hook.h`、`los_hook_types.h`、`los_list.h`、`los_reg.h` |
| `components/cppsupport` | `kernel/include` | `los_cppsupport.h` |

因此，编译应用代码时通过编译选项 `-I` 添加 `kernel/include` 目录即可使用上述接口，不再需要添加 `arch/include`、`utils` 目录；GN 工程中该目录写作 `//kernel/liteos_m/kernel/include`。源码中仅写文件名的 `#include` 不需要修改，需要修改的是构建脚本、工程文件中带旧目录的 include 路径。`arch/include` 下仅保留转发到新位置的同名 `los_interrupt.h`，原有包含路径仍可使用。

另外，6.1 的公开头文件 `kernel/include/los_sortlink.h` 属于内核内部接口，7.1 已移至内部头文件 `kernel/base/include/los_sortlink_pri.h`，不再对外提供。

**（2）`kal/` 目录迁移。**

6.1 的 `kal/` 目录在 7.1 中已拆分到以下目录：

| 6.1 目录 | 7.1 目录 | 内容 |
|---|---|---|
| `kal/cmsis` | `compat/cmsis` | CMSIS 兼容接口的头文件：`cmsis_os.h`、`cmsis_os2.h`、`hos_cmsis_adp.h`、`kal.h` |
| `kal/posix` | `lib/posix` | POSIX 接口的实现及头文件 |
| `kal/libc` | `lib/libc` | libc 移植层及其提供的 POSIX 头文件（`time.h`、`mqueue.h`、`semaphore.h`、`poll.h`、`sched.h` 等） |

带 `kal/` 路径的 `#include` 以及构建脚本中的 include 目录需要改为新路径，仅写文件名的 `#include` 不受影响。未修改的现象：`fatal error: cmsis_os2.h: No such file or directory`。

**（3）扩展组件的头文件随目录调整迁移。**

| 6.1 目录 | 7.1 目录 | 头文件举例 |
|---|---|---|
| `components/backtrace`、`components/cpup`、`components/dynlink`、`components/exchook`、`components/lms`、`components/power`、`components/signal`、`components/trace` | `kernel/extended/` 下的同名目录（公开头文件移至 `kernel/include`） | `kernel/include` 下的 `los_cpup.h`、`los_pm.h`、`los_trace.h` |
| `components/fs` | `fs` | 文件系统头文件 |
| `components/shell/include` | `shell/include` | `shell.h` |

目录调整的整体情况见《release-notes-7.1.md》§2.10。

### 2.2 已废弃的接口及替代接口

7.1 中以下 5 处接口写法已废弃，建议升级时改用替代接口。旧写法在默认配置下仍可编译，规则见 §2.3。

| 已废弃的用法 | 废弃原因 | 7.1 替代接口 | 未开启 `OBSOLETE_API` 的现象 |
|---|---|---|---|
| `LOS_TaskCreate`、`LOS_TaskCreateOnly` 通过 `TSK_INIT_PARAM_S` 的 `stackAddr` 成员传入任务栈 | 同一接口同时承担动态栈与静态栈，静态栈代码无法单独裁剪 | `LOS_TaskCreateStatic`、`LOS_TaskCreateOnlyStatic`，栈顶由 `topStack` 参数传入 | `error: 'TSK_INIT_PARAM_S' has no member named 'stackAddr'` |
| `LOS_QueueCreateStatic` 的 6 参数形态（`staticMem` 不携带内存长度） | 内存长度未传入，无法校验传入的内存是否足够 | `LOS_QueueCreateStatic` 的 7 参数形态：新增 `memSize`，内存指针改为第 6 个参数 `queueMem` | `error: too few arguments to function 'LOS_QueueCreateStatic'` |
| `LOS_SwtmrCreate` 的 7 参数形态（含 `rouses`、`sensitive`，需 `BASE_CORE_SWTMR_ALIGN`） | 原型随 `LOSCFG_BASE_CORE_SWTMR_ALIGN` 的取值变化，参数个数不固定 | 统一的 5 参数形态，对齐通过 `mode` 与 `LOS_SWTMR_ALIGN_FLAG` 按位或表达 | `error: too many arguments to function 'LOS_SwtmrCreate'` |
| `LOS_CpupUsageMonitor`、`LOS_HistorySysCpuUsage` 等接口使用 `CPUP_LESS_THAN_1S` 作为统计模式 | cpup 改为按历史记录区间统计，不再提供不足 1 秒的统计模式 | `CPUP_ALL_TIME`（自系统启动以来的 CPU 占用率）；`CPUP_IN_10S`、`CPUP_IN_1S` 名称不变（`kernel/include/los_cpup.h`） | `error: 'CPUP_LESS_THAN_1S' undeclared` |
| `LOS_CppSystemInit` 的 2 参数形态 | 未说明调用时所处的初始化阶段（scatter 加载前、后或不使用 scatter 加载） | 3 参数形态：新增 `flag` 参数，取 `BEFORE_SCATTER`、`AFTER_SCATTER` 或 `NO_SCATTER`（`kernel/include/los_cppsupport.h`） | `error: too few arguments to function 'LOS_CppSystemInit'` |

通过 CMSIS、POSIX 接口使用上述功能的应用无需修改：兼容层对任务已改用替代接口，对软定时器使用适配宏 `LOS_SWTMR_CREATE`，对队列随配置使用当前形态。

### 2.3 历史版本兼容性说明

`OBSOLETE_API` 涉及的接口即 §2.2 表中的 5 处写法。对 6.1 接口写法的兼容遵循以下规则：

- **保留期限**：废弃的 API 至少保留 5 个版本，之后在充分告知后删除。请在保留期内完成替换。
- **保留方式**：旧写法由 Kconfig `OBSOLETE_API`（`kernel/Kconfig`，默认 y）保留。默认配置下旧写法仍可编译，暂不修改代码的产品无需额外配置；关闭该项后旧写法编译报错，现象见 §2.2 表中最后一列。
- **多核约束**：启用 `KERNEL_SMP` 时 `OBSOLETE_API` 不可选，旧写法均需按 §2.2 替换。
- **新旧接口的编译关系**：`OBSOLETE_API` 开启时，任务的新旧接口可以同时使用；队列和软定时器只能编译旧形态，替代接口需要关闭 `OBSOLETE_API`。软定时器的适配宏 `LOS_SWTMR_CREATE` 不受此限制，两种配置下均可编译。
- **cpup**：开启 `OBSOLETE_API` 时 cpup 沿用 6.1 的实现；关闭后换用新的实现，`CPUP_ALL_TIME` 以及 `LOS_AllCpuUsage`、`LOS_CpupReset`、`LOS_CpupStart`、`LOS_CpupStop` 4 个接口仅在关闭时提供（`kernel/include/los_cpup.h`）。
- **静态内存配置**：静态队列和静态任务栈需要分别开启 `QUEUE_STATIC_ALLOCATION`（默认 n）和 `TASK_STACK_STATIC_ALLOCATION`（默认 y），旧用法与替代接口均需开启上述配置。

由于队列、软定时器的替代接口和 cpup 的新接口仅在关闭 `OBSOLETE_API` 时提供，建议在代码完成替换后关闭 `OBSOLETE_API`，以使用新的接口形态。

---

## 3. 配置

### 3.1 配置的定义位置从 `target_config.h` 变化为 Kconfig

6.1 由板级 `target_config.h` 直接定义宏，7.1 改由 Kconfig 统一生成。各配置项的说明、默认值以及配置项之间的依赖和联动关系（`depends on`、`select`）集中定义在 Kconfig 文件中，减少了手工定义宏时的遗漏和冲突；各产品的配置文件只需写出与默认值不同的配置项。宏名几乎全部保留，默认值总体与 6.1 一致。6.1 的 133 个配置项在 7.1 中全部保留，绝大多数配置保持原有设置即可，需要核对的例外见 §3.2。升级后建议使用 `make menuconfig`（或 hb 配置流程）逐项检查板级配置。

以 an386 为例。6.1 中配置直接定义在板级 `target_config.h` 中：

```c
#define LOSCFG_BASE_CORE_TICK_PER_SECOND    (100UL)
#define LOSCFG_BASE_IPC_MUX_LIMIT           24
```

7.1 中配置定义在产品的内核配置文件 `kernel_configs/debug.config` 中（release 版本使用 `release.config`）：

```
LOSCFG_BASE_IPC_MUX_LIMIT=24
```

配置文件中未写出的配置项采用 Kconfig 默认值，例如上例中未写出的 `LOSCFG_BASE_CORE_TICK_PER_SECOND` 默认值为 100。编译时该文件生成为 `out/<板>/<产品>/config.h` 并预先注入内核源文件，因此这些宏不应再定义在 `target_config.h` 中。

6.1 中还有一部分配置项没有默认值，由板级 `target_config.h` 显式定义，未定义时即关闭。7.1 中这类配置项未写出时采用 Kconfig 默认值，其中默认开启的有：非对齐访问异常（`ARCH_UNALIGNED_EXC`，`arch/Kconfig`）、CMSIS 兼容接口（`KAL_CMSIS`，`compat/cmsis/Kconfig`）、POSIX 接口（`POSIX_API` 及 `POSIX_THREAD_API`、`POSIX_CLOCK_API` 等，`lib/posix/Kconfig`）；libc 的默认选择为 musl（`lib/libc/Kconfig`）。6.1 中未开启上述功能或使用其余 libc 的产品，需在配置文件中显式设置，否则升级后按默认值生效。

7.1 新增的可选功能（tick 周期模式、互斥锁按优先级等待、内存算法等）默认值均与 6.1 行为一致，升级时无需修改；选型方法见《release-notes-7.1.md》。

### 3.2 需要核对的配置项

下表列出 6.1 到 7.1 位置、名称或默认值发生变化的配置项，升级时需逐项核对；第一项默认行为有变化，所有单板均需检查；其余各项仅在使用对应功能时需要处理。

| 配置 | 6.1 | 7.1 | 迁移动作 |
|---|---|---|---|
| `LOS_HwiCreate` 创建后是否使能中断 | 创建中断时同时使能 | 新增 Kconfig `HWI_ENABLE_ON_CREATE`（`kernel/Kconfig`，默认 n）：默认仅登记回调并设置优先级，不使能 | 需要创建即使能的，在配置文件中设置 `LOSCFG_HWI_ENABLE_ON_CREATE=y`；保持默认配置时，创建后需调用 `LOS_HwiEnable`，否则中断不会触发 |
| 信号功能 | 默认关闭（`LOSCFG_KERNEL_SIGNAL` 未定义时为 0） | Kconfig `KERNEL_SIGNAL`（`kernel/extended/signal/Kconfig`），默认 y；仅在 Cortex-M 且启用扩展内核（`KERNEL_EXTKERNEL`）时可选，RAM 预设为 Tiny/Small 时为 n | 6.1 中未开启信号功能的产品，在配置文件中设置 `LOSCFG_KERNEL_SIGNAL=n`；未设置时升级后信号功能开启，代码体积增加 |
| 内存泄漏检查记录的调用栈层数 | `LOSCFG_MEM_OMIT_LR_CNT` 默认 4，`LOSCFG_MEM_RECORD_LR_CNT` 默认 3 | Kconfig `MEM_OMIT_LR_CNT` 默认 3，`MEM_RECORD_LR_CNT` 默认 4（仓根 `Kconfig`）；仅在开启内存泄漏检查（`MEM_LEAKCHECK`）时生效 | 依赖这两项默认值的产品，在配置文件中显式设置 `LOSCFG_MEM_OMIT_LR_CNT` 和 `LOSCFG_MEM_RECORD_LR_CNT` |
| 中断处理函数是否带参数 | 板级 `target_config.h` 中定义的宏 `LOSCFG_PLATFORM_HWI_WITH_ARG`，默认 0，处理函数原型为 `VOID (*)(void)` | Kconfig `HWI_WITH_ARG`（`kernel/Kconfig`），默认 n，处理函数原型为 `VOID (*)(void)`，旧宏不再识别 | 默认行为与 6.1 相同，一般无需修改。6.1 中开启了该宏的板级需在配置文件中设置 `LOSCFG_HWI_WITH_ARG=y`，并将处理函数原型改为 `VOID (*)(VOID *parm)`；未修改的现象：编译报 `incompatible pointer type` |
| 互斥锁创建者记录 | Kconfig `MUTEX_CREATE_TRACE`（调试用，默认 n） | 变更为 Kconfig `BASE_IPC_MUX_CREATOR`（`kernel/Kconfig`，默认 n），开启后 `LOS_MuxCreate` 自动记录创建者（`kernel/base/los_mux.c`）；旧配置项已无对应实现 | 已开启该功能的单板需将配置项改为 `BASE_IPC_MUX_CREATOR`，不再选择 `MUTEX_CREATE_TRACE` |
| `LOSCFG_BASE_IPC_QUEUE` | 板级 `target_config.h` 中定义，未定义时 `los_config.h` 提供默认值 1 | 不再提供默认值，改由 Kconfig `BASE_IPC_QUEUE` 生成（`kernel/Kconfig`，默认 y），数量由 `BASE_IPC_QUEUE_LIMIT` 配置（`kernel/Kconfig`，默认 6） | 默认仍为开启，一般无需修改；选择 RAM 预设 Tiny/Small 时该项为 n，需要使用队列的单板应在配置文件中显式设置 `LOSCFG_BASE_IPC_QUEUE=y` |

其余同名配置项（arch 选择、编译器与优化选项、平台选择、POSIX/FS 开关、调试与 trace 开关等）保持原有设置即可。

---

## 4. 常见问题

以下是升级到 7.1 后可能遇到的问题。

### 4.1 任务模块编译报错

**问题现象**

编译报错，常见报错如下：

- `implicit declaration of function 'OS_TCB_FROM_TID'`
- `invalid use of incomplete typedef 'LosTaskCB'`
- `'OS_TASK_STATUS_RUNNING' undeclared`（`OS_TASK_STATUS_*`、`OS_TASK_FLAG_*` 系列宏同理）
- `'g_losTask' undeclared`（`g_losTaskLock`、`g_taskMaxNum`、`g_taskCBArray`、`g_idleTaskID`、`g_swtmrTaskID` 同理）

**可能原因**

这些宏、结构体和全局变量属于内核内部定义，不属于对外接口，不支持直接使用。7.1 中它们已从公开头文件 `los_task.h` 移至内部头文件。

**解决措施**

按表改用公开接口（`kernel/include/los_task.h`）：

| 使用的内部定义 | 替代的公开接口 |
|---|---|
| `OS_TCB_FROM_TID()`、`LosTaskCB` 成员 | `LOS_TaskInfoGet()` 获取 `TSK_INFO_S`（编号、名称、优先级、栈使用情况等），或 `LOS_TaskPriGet()`、`LOS_TaskNameGet()`、`LOS_CurTaskNameGet()` |
| `OS_TASK_STATUS_*`、`OS_TASK_FLAG_*` | 公开头文件未提供对应常量，`LOS_TaskStatusGet()` 的返回值暂无法解读 |
| `g_losTask`、`g_losTaskLock`、`g_taskMaxNum`、`g_taskCBArray`、`g_idleTaskID`、`g_swtmrTaskID` | 无公开替代 |

以获取当前任务的名称和编号为例，6.1 中直接读取任务控制块：

```c
LosTaskCB *taskCB = OS_TCB_FROM_TID(LOS_CurTaskIDGet());
PRINTK("cur task: %s (id %u)\n", taskCB->taskName, taskCB->taskID);
```

7.1 中改用 `LOS_TaskInfoGet()`（`kernel/include/los_task.h`），该写法在 6.1 上同样可编译：

```c
TSK_INFO_S info;
(VOID)LOS_TaskInfoGet(LOS_CurTaskIDGet(), &info);
PRINTK("cur task: %s (id %u)\n", info.acName, info.uwTaskID);
```

### 4.2 中断模块编译报错

**问题现象**

编译提示 `implicit declaration of function 'ArchHwiCreate'`（`ArchHwiDelete`、`ArchIsIntActive` 同理），链接报 `undefined reference to 'ArchHwiCreate'`。

**可能原因**

以 `Arch*` 开头的函数属于内核内部接口，不属于对外接口。7.1 中 `ArchHwiCreate`、`ArchHwiDelete`、`ArchIsIntActive` 已从公开头文件中删除。

**解决措施**

改用对应的公开接口：

| 使用的内部接口 | 替代的公开接口 |
|---|---|
| `ArchHwiCreate()` | `LOS_HwiCreate()` |
| `ArchHwiDelete()` | `LOS_HwiDelete()` |
| `ArchIsIntActive()` | 宏 `OS_INT_ACTIVE`（处于中断上下文时为真） |
| 其余 `Arch*` 函数 | 对应的 `LOS_*` 接口，如 `ArchIntLock()` → `LOS_IntLock()`、`ArchIntEnable()` → `LOS_HwiEnable()` |

其余 `Arch*` 函数即使仍有声明，也属于内部接口，不应在板级代码和驱动中直接调用。`LOS_HwiCreate()` 创建中断后默认不使能，处理方法见 §3.2。

### 4.3 调用 `LOS_QueueCreateStatic`、`LOS_SwtmrCreate` 等接口时编译报参数个数不匹配或成员不存在

**问题现象**

- `error: too few arguments to function 'LOS_QueueCreateStatic'`
- `error: too many arguments to function 'LOS_SwtmrCreate'`
- `error: 'TSK_INIT_PARAM_S' has no member named 'stackAddr'`
- `error: macro "LOS_QueueCreateStatic" passed 7 arguments, but takes just 6`
- `error: too few arguments to function 'LOS_SwtmrCreate'`
- `error: 'CPUP_LESS_THAN_1S' undeclared`
- `error: too few arguments to function 'LOS_CppSystemInit'`

**可能原因**

这几个接口有新旧两种形态，由 Kconfig `OBSOLETE_API` 决定编译哪一种，代码写法与配置不一致。旧写法需要开启 `OBSOLETE_API`（默认开启）；开启后队列和软定时器只能使用旧写法。新旧对照见 §2.2，兼容规则见 §2.3。

**解决措施**

可选择以下两种处理方式之一：

1. 按表迁移（推荐）：按 §2.2 改用替代接口。
2. 暂不修改：保持 `OBSOLETE_API` 默认开启，无需额外配置。启用 `KERNEL_SMP` 时该项不可选，仅能按方式 1 处理。

通过 CMSIS、POSIX 接口使用这些功能的代码不受影响。
