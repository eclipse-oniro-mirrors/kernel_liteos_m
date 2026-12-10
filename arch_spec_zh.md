```
.
├── arch                                                        --- 内核指令架构层代码
│   ├── arm                                                     --- ARM32架构
│   │   ├── arm9                                                --- arm9架构
│   │   │   └── gcc                                             --- gcc 编译工具链实现
│   │   ├── cortex-m0plus                                       --- Cortex-M0+架构
│   │   ├── cortex-m3                                           --- Cortex-m3架构
│   │   │   └── keil                                            --- Keil编译工具链实现
│   │   ├── cortex-m33                                          --- Cortex-m33架构
│   │   │   │── gcc                                             --- GCC编译工具链实现
│   │   │   │   │── NTZ                                         --- Cortex-m33非TrustZone架构实现
│   │   │   │   └── TZ                                          --- Cortex-m33 TrustZone架构实现
│   │   │   └── iar                                             --- IAR编译工具链实现
│   │   │       │── NTZ                                         --- Cortex-m33非TrustZone架构实现
│   │   │       └── TZ                                          --- Cortex-m33 TrustZone架构实现
│   │   ├── cortex-m4                                           --- Cortex-m4架构
│   │   │   │── gcc                                             --- GCC编译工具链实现
│   │   │   └── iar                                             --- IAR编译工具链实现
│   │   ├── cortex-m55                                          --- Cortex-m55架构
│   │   │   │── gcc                                             --- GCC编译工具链实现
│   │   │   │   │── NTZ                                         --- Cortex-m55非TrustZone架构实现
│   │   │   │   └── TZ                                          --- Cortex-m55 TrustZone架构实现
│   │   │   └── iar                                             --- IAR编译工具链实现
│   │   │       │── NTZ                                         --- Cortex-m55非TrustZone架构实现
│   │   │       └── TZ                                          --- Cortex-m55 TrustZone架构实现
│   │   └── cortex-m7                                           --- Cortex-m7架构
│   │       │── gcc                                             --- GCC编译工具链实现
│   │       └── iar                                             --- IAR编译工具链实现
│   ├── csky                                                    --- csky架构
│   │   └── v2                                                  --- csky v2架构
│   │       └── gcc                                             --- GCC编译工具链实现
│   ├── xtensa                                                  --- xtensa架构
│   │   └── lx6                                                 --- xtensa lx6架构
│   │       └── gcc                                             --- GCC编译工具链实现
│   ├── risc-v                                                  --- Risc-v架构
│   │   ├── nuclei                                              --- Nuclei架构
│   │   │   └── gcc                                             --- GCC编译工具链实现
│   │   └── src                                                 --- Risc-v通用架构代码
│   └── include
│       └── los_interrupt.h                                     --- 定义通用arch中断
├── compat                                                      --- 内核抽象层，提供内核对外接口，当前支持CMSIS接口和部分POSIX接口
│   └── cmsis                                                   --- CMSIS标准支持
├── components                                                  --- 移植可选组件，依赖内核，单独对外提供头文件
│   ├── debugtools                                              --- 调试工具
│   ├── embedded_smart                                          --- 嵌入式智能应用
│   ├── iar_tls                                                 --- IAR 工具链支持
│   └── net                                                     --- Network功能
├── docs                                                        --- 工程文档
├── drivers                                                     --- 驱动框架，提供中断控制器和定时器驱动
│   ├── interrupt                                               --- 中断控制器驱动
│   └── timer                                                   --- 定时器驱动
├── fs                                                          --- 文件系统
├── kernel                                                      --- 内核最小功能集代码
│   ├── include
│   │   ├── los_config.h                                        --- 功能开关和配置参数
│   │   ├── los_event.h                                         --- 事件
│   │   ├── los_membox.h                                        --- 静态内存管理
│   │   ├── los_memory.h                                        --- 动态内存管理
│   │   ├── los_mux.h                                           --- 互斥锁
│   │   ├── los_queue.h                                         --- 队列
│   │   ├── los_sched.h                                         --- 调度算法
│   │   ├── los_sem.h                                           --- 信号量
│   │   ├── los_tick.h                                          --- Tick时钟
│   │   ├── los_arch.h                                          --- 定义arch初始化
│   │   ├── los_atomic.h                                        --- 定义通用arch原子操作
│   │   ├── los_context.h                                       --- 定义通用arch上下文切换
│   │   ├── los_mpu.h                                           --- 定义通用arch内存保护
│   │   ├── los_timer.h                                         --- 定义通用arch定时器
│   │   ├── los_compiler.h                                      --- 编译工具配置，类型定义
│   │   ├── los_list.h                                          --- 双向链表
│   │   ├── los_reg.h                                           --- 寄存器读写宏定义
│   │   ├── los_debug.h
│   │   ├── los_error.h
│   │   ├── los_hook.h
│   │   └── arch_generic                                        --- 与CPU无关的通用实现
│   ├── base                                                    --- 内核最小功能集代码
│   │   └── utils
│   │       ├── internal
│   │       ├── BUILD.gn                                        --- Gn构建文件
│   │       ├── los_debug.c                                     --- Debug，printf相关
│   │       ├── los_error.c                                     --- 错误处理
│   │       └── los_hook.c                                      --- 钩子函数注册和调用
│   └── extended                                                --- 内核扩展组件
│       ├── backtrace                                           --- 栈回溯功能
│       ├── cppsupport                                          --- C++支持
│       ├── cpup                                                --- CPUP功能
│       ├── dynlink                                             --- 动态加载与链接
│       ├── dynload                                             --- 动态加载
│       ├── exchook                                             --- 异常钩子
│       ├── hpl                                                 --- 高性能日志
│       ├── lms                                                 --- Lite memory sanitizer 机制
│       ├── power                                               --- 低功耗管理
│       ├── signal                                              --- signal支持
│       └── trace                                               --- trace 工具
├── lib                                                         --- 库
│   ├── libc                                                    --- libc 适配
│   ├── libsec                                                  --- 安全函数库
│   ├── liteos_libc                                             --- libc 存根函数
│   └── posix                                                   --- POSIX标准支持
├── shell                                                       --- shell功能
├── testsuites                                                  --- 内核测试用例
└── tools                                                       --- 内核工具
```

