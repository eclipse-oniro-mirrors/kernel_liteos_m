# LiteOS-M 7.1 版本说明

本文介绍 7.1 相对 6.1 新增的功能、启用方法与默认配置，以及已废弃的接口写法。代码基线：6.1 = OpenHarmony 6.1 的 `kernel_liteos_m` 仓；7.1 = OpenHarmony 7.1 的 `kernel_liteos_m` 仓。已有产品的升级方法见《upgrade-guide-6.1-to-7.1.md》；逐条提交记录见仓根 `CHANGELOG.md`。

## 1. 概览

- **接口**：公开接口只增不删。`LOS_*` 171 → 305，CMSIS `os*` 80 → 85，POSIX 头文件 8 → 12（接口数按函数名去重，宏别名不重复计数）。其中 5 处旧写法已废弃，由 `OBSOLETE_API` 保留，涉及的接口和保留期限见 §3。
- **配置**：配置项 133 → 332（不含未发布单板与架构专属的配置项）。新增的 199 个里，48 个是新芯片和架构支持，26 个是测试和调试项，125 个是内核功能开关，其中大部分由 6.1 已有的开关迁移至 Kconfig。
- **构建**：hb 流程与 6.1 一致。

## 2. 新增功能

7.1 新增的能力分为九类，见下表。多数新增功能默认关闭，按需开启；新增选项的默认值汇总见 §2.11，默认值与 6.1 不同的配置项见升级指南 §3.2。

| 领域 | 新增内容 |
|---|---|
| 多核支持 | SMP 多核调度，任务可绑定 CPU |
| 架构支持 | Cortex-M 统一架构目录，新增 Cortex-M0+ 支持；RISC-V 统一实现 |
| 中断框架与驱动层 | 统一的中断管理实现；中断抢占、中断下半部；内置 3 种中断控制器驱动 |
| 时间管理 | tick 周期模式；内置 2 种 tick 定时器驱动 |
| 内存管理 | 动态内存算法可选；内核 RAM 预设 |
| 任务与 IPC | 互斥锁按优先级等待；读写信号量；环形缓冲区 |
| 低功耗 | runstop 模式；深度睡眠分层实现 |
| 日志、调试与 Shell | 高性能日志；魔术键；调度时延优化；调度统计；新增 Shell 命令 |
| 接口与文件系统 | POSIX 新增 `select` 等接口；CMSIS 新增 5 个接口；YAFFS2 文件系统 |

### 2.1 多核支持

7.1 新增 SMP 多核支持，由 `KERNEL_SMP` 开启（默认关闭，`kernel/Kconfig`）。开启后，核数由 `KERNEL_SMP_CORE_NUM` 配置（默认 2）。任务可通过 `LOS_TaskCpuAffiSet()` 设置允许运行的 CPU，通过 `LOS_TaskCpuAffiGet()` 查询；内核通过核间中断接口 `LOS_HwiSendIpi()` 通知其余核进行调度。在其余核上结束的任务，默认由软件定时器周期回收（`KERNEL_SMP_GC_SWTMR`）；开启 `KERNEL_SMP_TASK_SYNC` 后，跨核的任务操作同步完成。

启用 `KERNEL_SMP` 时有以下约束：

- tick 只能选择周期模式，见 §2.4。
- `OBSOLETE_API` 不可选，6.1 的旧接口写法不再支持。
- CMSIS 兼容接口不可选（`KAL_CMSIS`，`compat/cmsis/Kconfig`）。

### 2.2 架构支持

- **Cortex-M 统一架构目录**：`ARCH_CORTEX_M_UNIFIED`（默认关闭，`arch/arm/Kconfig`）。开启后各 Cortex-M 型号共用 `arch/arm/cortex_m/` 下的一套源码，通过配置项区分型号，当前覆盖 M0+/M4/M7/M33/M55；关闭时每个 CPU 使用各自的目录，与 6.1 一致。该选项适用于同时维护多款 Cortex-M 产品的场景。Cortex-M0+ 为 7.1 新增支持。
- **RISC-V**：新增统一实现目录 `arch/risc-v/src/`，覆盖 qemu riscv32 virt 平台；新增 qemu riscv32 virt 平台的配置项，以及位操作、浮点、向量等指令集扩展的配置项（`arch/risc-v/Kconfig`）；新增双精度浮点（`ARCH_FPU_DOUBLE`）和 cache 维护接口（`ARCH_CACHE`）的配置项（`arch/Kconfig`）。
- **平台**：仓根 `Kconfig` 的 Chip 列表新增 ws63_m 等平台，完整列表以该处为准。

### 2.3 中断框架与驱动层

7.1 新增内核统一的中断管理实现（`kernel/base/los_hwi.c`）。中断的创建、使能、屏蔽等公共逻辑由内核实现，中断控制器之间的差异由驱动层（`drivers/interrupt/`）承接，由 `ARCH_INTERRUPT_TAKEOVER` 开启（默认开启，`kernel/Kconfig`）；关闭后由平台提供中断入口和相应接口。

驱动层内置 3 种中断控制器驱动（均位于 `drivers/interrupt/`），由所选处理器核或平台配置自动选中：

| 驱动文件 | 适用范围 |
|---|---|
| `arm_nvic.c` | Cortex-M 系列（NVIC） |
| `riscv_himideerv200_plic.c` | RISC-V 平台（PLIC） |
| `riscv_lcmp_clic.c` | RISC-V 平台（CLIC） |

中断框架同时新增以下能力：

| 能力 | 配置项 | 默认 | 说明 |
|---|---|---|---|
| 中断抢占 | `ARCH_INTERRUPT_PREEMPTION`（`kernel/Kconfig`） | 关闭 | 支持中断嵌套，高优先级中断可以打断正在处理的低优先级中断 |
| 中断下半部 | `HWI_BOTTOM_HALF`（`kernel/Kconfig`） | 关闭 | 中断处理程序通过 `LOS_HwiBhworkAdd()` 登记工作，由内核任务在任务上下文执行；工作项数量上限由 `HWI_BOTTOM_HALF_WORK_LIMIT` 配置（默认 16） |
| 中断响应计数 | `IRQ_RESP_COUNT`（`kernel/Kconfig`） | 开启 | 统计每条中断线的响应次数，通过 `LOS_HwiRespCntGet()` 读取 |
| 中断创建即使能 | `HWI_ENABLE_ON_CREATE`（`kernel/Kconfig`） | 关闭 | 开启后 `LOS_HwiCreate` 在创建中断时即使能，与 6.1 一致；默认值与 6.1 不同，见升级指南 §3.2 |
| 中断处理函数带参数 | `HWI_WITH_ARG`（`kernel/Kconfig`） | 关闭 | 关闭时处理函数类型为 `VOID (*)(void)`，与 6.1 相同；开启后为 `VOID (*)(VOID *parm)`，可获取 `LOS_HwiCreate` 传入的 `arg`。6.1 中开启了 `LOSCFG_PLATFORM_HWI_WITH_ARG` 的单板需开启该项，见升级指南 §3.2 |
| 中断处理函数双参形态 | `HWI_ARG_TWO`（`kernel/Kconfig`） | 关闭 | 需先开启 `HWI_WITH_ARG`。开启后，带 `irqParam` 注册的处理函数按 `handler(swIrq, pDevId)` 双参调用，`irqParam` 指向的结构体在创建时拷贝到内核内存；关闭时为 `handler(pDevId)` 单参形态 |

此外，中断接口在 6.1 的基础上新增 `LOS_HwiSetPriority()`、`LOS_HwiSetAffinity()`、`LOS_HwiTrigger()`、`LOS_HwiClear()`、`LOS_HwiCurIrqNum()`、`LOS_HwiPreHookReg()`、`LOS_HwiPostHookReg()` 等。

### 2.4 时间管理

#### 2.4.1 tick 周期模式

6.1 仅支持一种 tick 工作方式：定时器不按固定周期运行，每次 tick 中断处理完成后，按最近的到期时间重新设置定时器。7.1 新增可选的周期 tick 模式（Tick Mode 选择项，`kernel/Kconfig`），默认仍为原方式。

| 选项 | 行为 | 适用场景 |
|---|---|---|
| `KERNEL_TICKLESS_GLOBAL`（默认，`kernel/Kconfig`） | 定时器每次仅运行一个周期，处理完成后按下一个到期时间重新设置；定时按硬件计数周期计算，精度较高 | 保持默认，行为与 6.1 一致 |
| `KERNEL_TICK_PERIODIC`（`kernel/Kconfig`） | 定时器按固定间隔产生 tick，间隔由 `BASE_CORE_TICK_PER_SECOND` 决定；定时按 tick 数计算，精度是一个 tick | 适用于需要固定周期 tick 的场景 |

配置方法：在 menuconfig 的 Tick Mode 中选择，或在产品内核配置文件中设置 `LOSCFG_KERNEL_TICK_PERIODIC=y`。存在以下两点约束：

- 启用 `KERNEL_SMP` 时 tickless 全局模式不可选（`kernel/Kconfig`），仅可选择周期模式。
- 排序链默认为单链表（`BASE_CORE_USE_SINGLE_LIST`）；多链表排序链 `BASE_CORE_USE_MULTI_LIST` 只在周期模式下可选（`kernel/Kconfig`）。

#### 2.4.2 tick 定时器驱动

产生 tick 需要一张 `ArchTickTimer` 函数表，内核初始化时通过 `ArchSysTickTimerGet()` 获取该函数表（7.1 `kernel/base/los_tick.c`，该处写作宏别名 `LOS_SysTickTimerGet`，`kernel/include/los_timer.h`）。6.1 仅有一个来源：所选 CPU 的 arch 目录下的 `los_timer.c`。7.1 保留该实现，并新增以下可选驱动，默认均不开启。

| 选项 | 适用 | 作用 |
|---|---|---|
| 不配置 | 所有单板 | 沿用 arch 目录下的 `los_timer.c`，与 6.1 一致 |
| `CORTEX_M_SYSTICK`（`drivers/timer/Kconfig`） | Cortex-M0+/M3/M4/M7/M55 | 通过 `drivers/timer/cortex_m_systick.c` 操作片内 SysTick，自动选中 `TIMER_ARCH_BRIDGE` |
| `TIMER_ARCH_BRIDGE`（`drivers/timer/Kconfig`） | 随上一项启用 | 将 HAL 定时器接口转换为 `ArchTickTimer` 函数表；内核提供 `ArchSysTickTimerGet()` 的默认实现（`drivers/timer/timer_arch_bridge.c`），板级可实现同名函数以替换 |
| `DW_APB_TIMER`（`drivers/timer/Kconfig`） | RISC-V，仅周期 tick 模式可用（`drivers/timer/Kconfig`） | `drivers/timer/dw_apb_timer.c` 提供函数表，`ArchSysTickTimerGet()` 同样可由板级替换（`drivers/timer/dw_apb_timer.c`） |
| `ARCH_TIMER_VENDOR`（`arch/Kconfig`） | 板级自行提供 tick | 不再编译 arch 目录下的 `los_timer.c`，由板级实现 `ArchSysTickTimerGet()` |

上述两个驱动均会选中 `ARCH_TIMER_VENDOR`（`drivers/timer/Kconfig`），选中后 arch 目录下的 `BUILD.gn` 不再编译 `los_timer.c`（`arch/arm/cortex-m4/gcc/BUILD.gn`）。

启用 `TIMER_ARCH_BRIDGE` 且未使用片内 SysTick 驱动时，板级需实现 `HalClockTickTimerReload`（`drivers/timer/include/hal_timer.h`）。

### 2.5 内存管理

- **动态内存算法可选**：提供 `KERNEL_MEM_TLSF`（默认）、`KERNEL_MEM_BESTFIT`、`KERNEL_MEM_BESTFIT_LITTLE` 三种算法（`kernel/base/mem/Kconfig`）。6.1 只有固定的内存管理算法，不可选择。
- **内核 RAM 预设**：`KERNEL_RAM_PRESET`（默认关闭，`kernel/Kconfig`）。开启后按内存大小选择一组配置：Tiny（约 2KB RAM）、Small（约 5KB RAM）、Standard（约 10KB RAM），各项仍可单独调整。
- **membox 动态分配**：`KERNEL_MEMBOX_DYNAMIC`（默认关闭，`kernel/base/mem/Kconfig`）。开启后 membox 的内存块从堆中动态分配。

### 2.6 任务与 IPC

- **互斥锁按优先级等待**：`MUTEX_WAITMODE_PRIO`（默认 `MUTEX_WAITMODE_FIFO`，`kernel/Kconfig`）。开启后，等待同一把锁的任务按优先级从高到低依次获得锁。
- **读写信号量**：`BASE_IPC_RWSEM`（默认关闭，`kernel/Kconfig`）。支持多个任务同时读、单个任务独占写，新增 `LOS_RwsemCreate()`、`LOS_RwsemPendRead()`、`LOS_RwsemPendWrite()` 等 7 个接口。
- **环形缓冲区**：`KERNEL_RINGBUF`（默认关闭，`kernel/Kconfig`）。新增 `LOS_RingbufInit()`、`LOS_RingbufWrite()`、`LOS_RingbufRead()` 等 6 个接口。
- **位图接口**：新增 `LOS_BitmapSet()`、`LOS_BitmapClr()`。
- **队列部分读**：`QUEUE_READ_PARTIAL`（默认开启，`kernel/Kconfig`）。读缓冲区小于消息长度时，只读取缓冲区大小的数据，与 6.1 行为一致；关闭后该情况返回 `LOS_ERRNO_QUEUE_READ_SIZE_TOO_SMALL`。

### 2.7 低功耗

在 6.1 已有的电源管理框架（`KERNEL_PM`）基础上，7.1 新增两种睡眠模式，默认均关闭（`kernel/Kconfig`）：

- **runstop 模式**（`KERNEL_RUNSTOP`）：休眠前将系统镜像保存为快照，唤醒后从快照恢复运行。
- **深度睡眠分层实现**（`KERNEL_DEEPSLEEP_RETENTION`）：平台按挂起配置、进入睡眠、恢复配置、系统唤醒四个环节分别注册钩子函数，内核在睡眠前后完成 tick 补偿。

### 2.8 日志、调试与 Shell

- **高性能日志**：`KERNEL_HPL`（默认关闭，`kernel/Kconfig`，需开启扩展内核和 libc）。日志的静态信息只记录一次，记录路径仅打包参数，可读日志由上位机的解压工具还原。该功能需要 GCC 工具链。
- **调度时延优化**：`SCHED_LATENCY`（`kernel/Kconfig`，Cortex-M3/M4/M7 默认开启）。调度决策在触发调度时完成，PendSV 只负责寄存器的保存与恢复，从而缩短调度时延并减少 PendSV 的栈使用。
- **调度统计**：`DEBUG_SCHED_STATISTICS`（默认关闭，`kernel/Kconfig`）。开启后可使用 `schedstatstart`、`schedstatstop`、`schedstatinfo` 命令统计各 CPU 的调度情况。
- **CPU 占用率统计（cpup）新增接口**：`LOS_CpupStart()` 和 `LOS_CpupStop()` 用于启动和停止统计，`LOS_CpupReset()` 用于复位统计结果，`LOS_AllCpuUsage()` 用于获取指定数量任务或中断的 CPU 占用率。
- **魔术键**：`ENABLE_MAGICKEY`（默认关闭，`shell/Kconfig`）。通过 Ctrl 组合键执行调试操作，例如 Ctrl+T 显示任务信息，Ctrl+Z 列出全部魔术键。
- **Shell 新增命令**：`dmesg`（查看内核日志缓冲区）、`watch`（周期性执行命令并刷新输出）、`swtmr`（查看软件定时器）、`systeminfo`（查看内核模块的使用情况）。

### 2.9 接口与文件系统

- **POSIX 接口**（`lib/posix/`）新增以下实现：
  - `select()`。
  - `sched_yield()`、`sched_getaffinity()`、`sched_setaffinity()`。
  - 读写锁接口 `pthread_rwlock_*`。
  - 64 位时间接口，如 `localtime64()`、`mktime64()`。
  - 时区和夏令时接口，如 `settimezone()`、`dst_enable()`。
- **CMSIS 接口**：由 80 个增加到 85 个，新增 `osThreadNewExt()`、`osThreadSetPolicy()`、`osMutexGetName()`、`osMs2Tick()`、`osKernelGetTick2ms()`。
- **文件系统**：新增 YAFFS2 文件系统（`FS_YAFFS`，默认关闭，`fs/yaffs2/Kconfig`）。开启 `FS_VFS_POLL`（默认关闭，`fs/vfs/Kconfig`）后，`poll()`、`select()` 可以查询文件描述符。

### 2.10 代码结构调整

7.1 新增顶层目录 `drivers`（驱动层）。兼容接口、libc 适配、Shell 和文件系统由 `kal`、`components` 目录调整到顶层目录 `compat`、`lib`、`shell`、`fs`；原 `utils` 目录并入 `kernel/base/utils`；`kernel` 目录由 `src`、`include` 两部分调整为 `base`、`extended`、`include` 三部分。头文件位置的变化见升级指南 2.1。

### 2.11 新增可选项的默认值

下表汇总新增可选项的默认值，各选项的说明见对应章节。除 `HWI_ENABLE_ON_CREATE` 外，各选项的默认行为与 6.1 一致。

| 功能 | 选项 | 默认 | 说明 |
|---|---|---|---|
| 互斥锁等待顺序 | `MUTEX_WAITMODE_FIFO` / `MUTEX_WAITMODE_PRIO` | FIFO | §2.6 |
| 排序链 | `BASE_CORE_USE_SINGLE_LIST` / `BASE_CORE_USE_MULTI_LIST` | 单链表 | §2.4 |
| 动态内存算法 | `KERNEL_MEM_TLSF` / `KERNEL_MEM_BESTFIT` / `KERNEL_MEM_BESTFIT_LITTLE` | TLSF | §2.5 |
| membox 算法 | `KERNEL_MEMBOX_STATIC` / `KERNEL_MEMBOX_DYNAMIC` | 静态 | §2.5 |
| 内核 RAM 预设 | `KERNEL_RAM_PRESET`，开启后可选择 Tiny / Small / Standard | 关闭 | §2.5 |
| 队列部分读 | `QUEUE_READ_PARTIAL` | 开启 | §2.6 |
| arch 源码目录 | `ARCH_CORTEX_M_UNIFIED` | 关闭，每个 CPU 一份目录 | §2.2 |
| 中断创建即使能 | `HWI_ENABLE_ON_CREATE` | 关闭 | §2.3 |
| 中断处理函数带参数 | `HWI_WITH_ARG` | 关闭 | §2.3 |
| 中断处理函数双参形态 | `HWI_ARG_TWO` | 关闭 | §2.3 |
| 旧接口写法 | `OBSOLETE_API` | 开启 | §3 |

6.1 已有配置项中默认值发生变化的（信号功能 `KERNEL_SIGNAL` 等）见升级指南 §3.2。全部配置项可通过 `make menuconfig` 查看。

## 3. 已废弃的接口写法

以下 5 处 6.1 的接口写法在 7.1 中已废弃，由 Kconfig `OBSOLETE_API`（`kernel/Kconfig`，默认开启）保留，开启时仍可编译。这些写法自 7.1 起至少保留 5 个版本，保留期满后删除，届时使用这些写法的代码将无法编译。

- **任务**：`LOS_TaskCreate()`、`LOS_TaskCreateOnly()` 通过 `TSK_INIT_PARAM_S` 的 `stackAddr` 成员传入任务栈。
- **队列**：`LOS_QueueCreateStatic()` 的 6 参数形态。
- **软件定时器**：`LOS_SwtmrCreate()` 的 7 参数形态（含 `rouses`、`sensitive` 参数，需开启 `BASE_CORE_SWTMR_ALIGN`）。
- **cpup**：统计模式 `CPUP_LESS_THAN_1S`。
- **C++ 初始化**：`LOS_CppSystemInit()` 的 2 参数形态。

通过 CMSIS、POSIX 接口使用上述功能的应用不受影响。启用 `KERNEL_SMP` 时 `OBSOLETE_API` 不可选，见 §2.1。替代接口、废弃原因和迁移方法见《upgrade-guide-6.1-to-7.1.md》§2.2。

## 4. 测试

- 测试套件新增几种模式（`testsuites/Kconfig`）：普通测试 `KERNEL_TEST`（默认）、仅编译 fuzz 镜像 `KERNEL_FUZZ`、均不选择。
- 新增开关：gcov 覆盖率 `TEST_KERNEL_COVERAGE`（`testsuites/Kconfig`）、压力测试 `KERNEL_TEST_PRESSURE`（`testsuites/Kconfig`）、用例耗时统计 `TEST_CASE_TIME_STAT`（`testsuites/Kconfig`）。
