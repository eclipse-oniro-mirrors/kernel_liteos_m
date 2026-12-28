# LiteOS-M Kernel Directory Structure

This document lists the directory structure of `kernel/liteos_m` and the purpose of each directory. Only the main public headers are listed under `kernel/include`.

```
.
├── arch                                                        --- Code of the kernel instruction architecture layer
│   ├── arm                                                     --- ARM32 architecture
│   │   ├── arm9                                                --- ARM9 architecture
│   │   │   └── gcc                                             --- Implementation of the GCC toolchain
│   │   ├── cortex-m0plus                                       --- Cortex-M0+ architecture
│   │   ├── cortex-m3                                           --- Cortex-m3 architecture
│   │   │   └── keil                                            --- Implementation of the keil toolchain
│   │   ├── cortex-m33                                          --- Cortex-m33 architecture
│   │   │   │── gcc                                             --- Implementation of the GCC toolchain
│   │   │   │   │── NTZ                                         --- Cortex-m33 Non-TrustZone architecture
│   │   │   │   └── TZ                                          --- Cortex-m33 TrustZone architecture
│   │   │   └── iar                                             --- Implementation of the IAR toolchain
│   │   │       │── NTZ                                         --- Cortex-m33 Non-TrustZone architecture
│   │   │       └── TZ                                          --- Cortex-m33 TrustZone architecture
│   │   ├── cortex-m4                                           --- Cortex-m4 architecture
│   │   │   │── gcc                                             --- Implementation of the GCC toolchain
│   │   │   ├── iar                                             --- Implementation of the IAR toolchain
│   │   │   └── keil                                            --- Implementation of the Keil toolchain
│   │   ├── cortex-m55                                          --- Cortex-m55 architecture
│   │   │   │── gcc                                             --- Implementation of the GCC toolchain
│   │   │   │   │── NTZ                                         --- Cortex-m55 Non-TrustZone architecture
│   │   │   │   └── TZ                                          --- Cortex-m55 TrustZone architecture
│   │   │   └── iar                                             --- Implementation of the IAR toolchain
│   │   │       │── NTZ                                         --- Cortex-m55 Non-TrustZone architecture
│   │   │       └── TZ                                          --- Cortex-m55 TrustZone architecture
│   │   ├── cortex-m7                                           --- Cortex-m7 architecture
│   │       │── gcc                                             --- Implementation of the GCC toolchain
│   │       └── iar                                             --- Implementation of the IAR toolchain
│   │   ├── cortex_m                                             --- Unified Cortex-M architecture code shared by all Cortex-M variants
│   │   └── common                                               --- Code common to the ARM architectures
│   ├── csky                                                    --- csky architecture
│   │   └── v2                                                  --- csky v2 architecture
│   │       └── gcc                                             --- Implementation of the GCC toolchain
│   ├── xtensa                                                  --- xtensa architecture
│   │   └── lx6                                                 --- xtensa lx6 architecture
│   │       └── gcc                                             --- Implementation of the GCC toolchain
│   ├── risc-v                                                  --- Risc-v architecture
│   │   ├── nuclei                                              --- Nuclei architecture
│   │   │   └── gcc                                             --- Implementation of the GCC toolchain
│   │   └── src                                                 --- General risc-v architecture
│   └── include
│       └── los_interrupt.h                                     --- Interrupts
├── build                                                       --- Build scripts and configuration
├── compat                                                      --- Kernel Abstraction Layer, APIs exposed externally, including CMSIS APIs and part of POSIX APIs
│   └── cmsis                                                   --- CMSIS
├── components                                                  --- Components available for porting and header files exposed externally
│   ├── debugtools                                              --- Debugging tools
│   ├── iar_tls                                                 --- IAR toolchain support
│   └── net                                                     --- Networking functions
├── docs                                                        --- Project documents
├── drivers                                                     --- Driver framework, providing interrupt controller and timer drivers
│   ├── interrupt                                               --- Interrupt controller drivers
│   └── timer                                                   --- Timer drivers
├── fs                                                          --- File systems
├── kernel                                                      --- Code for defining the minimum kernel function set
│   ├── include
│   │   ├── los_config.h                                        --- Configuration parameters
│   │   ├── los_event.h                                         --- Events management
│   │   ├── los_membox.h                                        --- Membox management
│   │   ├── los_memory.h                                        --- Heap memory management
│   │   ├── los_mux.h                                           --- Mutex
│   │   ├── los_queue.h                                         --- Queue
│   │   ├── los_sched.h                                         --- Scheduler
│   │   ├── los_sem.h                                           --- Semaphores
│   │   ├── los_tick.h                                          --- Tick
│   │   ├── los_task.h                                          --- Task management
│   │   ├── los_swtmr.h                                         --- Software timers
│   │   ├── los_interrupt.h                                     --- Interrupt management
│   │   ├── los_pm.h                                            --- Power management
│   │   ├── los_cpup.h                                          --- CPU usage statistics
│   │   ├── los_trace.h                                         --- Trace tool
│   │   ├── los_backtrace.h                                     --- Backtrace
│   │   ├── los_exchook.h                                       --- Exception hooks
│   │   ├── los_signal.h                                        --- Signal support
│   │   ├── los_perf.h                                          --- Performance analysis
│   │   ├── los_printf.h                                        --- Print output
│   │   ├── los_typedef.h                                       --- Type definitions
│   │   ├── los_init.h                                          --- Kernel initialization API
│   │   ├── los_rwsem.h                                         --- Reader/writer semaphores
│   │   ├── los_arch.h                                          --- Arch initialization
│   │   ├── los_atomic.h                                        --- Atomic operations
│   │   ├── los_context.h                                       --- Context switch
│   │   ├── los_mpu.h                                           --- Memory protection unit operations
│   │   ├── los_timer.h                                         --- Timer operations
│   │   ├── los_compiler.h                                      --- Compiler configuration
│   │   ├── los_list.h                                          --- Doubly linked list
│   │   ├── los_reg.h                                           --- Register macros
│   │   ├── los_debug.h
│   │   ├── los_error.h
│   │   ├── los_hook.h
│   │   └── arch_generic                                        --- Generic implementation independent of the CPU
│   ├── base                                                    --- Source code of the minimum kernel function set
│   │   └── utils
│   │       ├── internal
│   │       ├── BUILD.gn                                        --- Gn build config file
│   │       ├── los_debug.c                                     --- Debugging facilities
│   │       ├── los_error.c                                     --- Errors codes and definitions
│   │       └── los_hook.c                                      --- Hook function facilities
│   └── extended                                                --- Extended kernel components
│       ├── backtrace                                           --- Backtrace support
│       ├── cppsupport                                          --- C++ support
│       ├── cpup                                                --- CPU percent (CPUP)
│       ├── dynlink                                             --- Dynamic loading and linking
│       ├── dynload                                             --- Dynamic loading
│       ├── exchook                                             --- Exception hooks
│       ├── hpl                                                 --- High-performance logging
│       ├── lms                                                 --- Lite memory sanitizer functions
│       ├── power                                               --- Power management
│       ├── perf                                                --- Performance analysis
│       ├── signal                                              --- Signal support
│       └── trace                                               --- Trace tool
├── lib                                                         --- Libraries
│   ├── libc                                                    --- libc adaptation
│   ├── libsec                                                  --- Secure function library
│   ├── liteos_libc                                             --- libc stub functions
│   └── posix                                                   --- POSIX
├── shell                                                       --- Shell function
├── testsuites                                                 --- Kernel testsuites
└── tools                                                      --- Kernel tools
```

