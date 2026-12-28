# 通过 CMake 集成 GN 构建 LiteOS-M 内核的指南

本文指导产品在自己的 CMake 工程中构建 LiteOS-M 内核。内核源码由 GN 和 Ninja 编译，本身不使用 CMake，因此产品需要通过一个构建入口来衔接：产品把这个入口加入自己的 CMake 工程，构建时由它调用 GN 和 Ninja 编译内核，生成的静态库再由产品链接进固件。

这个入口就是 `build/gn/archive/` 下的归档入口，它把编译好的内核打包成一个静态库，也就是一个归档文件。产品只需在 CMake 工程中包含它提供的 `LiteOSMArchive.cmake`，具体方法见[归档入口说明](../build/gn/archive/README.md)。

1. 在产品侧维护板级 `.config`，由同一份有效配置生成 GN 的 `effective.gni` 和 C、汇编所用的配置头。
2. 提供工具链 profile，声明编译器、归档器、ISA、ABI 和头文件路径。板级代码、启动入口、链接脚本由产品提供。
3. 在产品 CMake 中包含 `build/gn/archive/LiteOSMArchive.cmake`。应用链接 `liteos_m::gn_archive`，板级和 OSAL 目标用 `PRIVATE` 链接 `liteos_m::gn_port`。启用 musl 的产品同时链接 `liteos_m::gn_musl`。
4. 其它构建系统可直接调用 `build/gn/archive/build_archive.py` 生成 `libliteos_m.a` 和可选的 `libliteos_m_musl.a`。按[有序清单](../build/gn/common/rv32_headers.txt)向应用发布 `public` 目录和生成配置头，移植层可额外使用 `port` 目录。

当前归档入口支持通用 RV32。GN 会拒绝未选择 `LOSCFG_ARCH_RISCV32` 的配置和依赖专用 SDK 的 Nuclei DemoSoC。原生构建仍按配置推导 `-march` 和 `-mabi`，外部构建使用产品提供的参数。内核、musl、板级对象和最终链接需使用兼容的 ISA 和 ABI。

在包含 CMake 入口前，可将板级 C、汇编和链接驱动参数按生效顺序分别传给 `LITEOS_M_GN_BOARD_FLAGS`、`LITEOS_M_GN_BOARD_ASM_FLAGS`、`LITEOS_M_GN_LINK_FLAGS`，使用 CMake 列表。配置阶段会检查显式目标选项与 profile 是否一致。产品与归档共用交叉工具链时，可设置 `LITEOS_M_GN_MATCH_CMAKE_TOOLS=ON` 核对编译器和归档器路径。检查范围见[工具链说明](../build/gn/archive/README.md#toolchain-checks)。

## 构建与验证

### 环境准备

- 主机工具：`python3`、`gn`、`ninja`。
- 内核配置：产品的有效配置 `effective.gni`；也可以提供产品的 `.config`，由 `generate_config.py` 生成 `effective.gni` 和配置头。
- 工具链 profile：一个 JSON 文件，声明编译器、归档器、ISA、ABI 和头文件路径，可以用 `generate_toolchain.py` 从产品的构建设置生成。

### 构建步骤

使用 CMake 的产品在产品工程中包含 `LiteOSMArchive.cmake`，随产品工程一起构建。其它构建系统可以直接调用归档入口，在内核仓根目录执行：

```sh
python3 build/gn/archive/build_archive.py \
  --config <effective.gni> --toolchain <profile.json> --build-dir <dir>
```

参数说明和 CMake 的接入方式见[轻量 GN 归档入口](../build/gn/archive/README.md)。

### 结果验证

- `<dir>/out/obj/libliteos_m.a` 已生成；启用 musl 时还会生成 `libliteos_m_musl.a`。
- 配置校验通过：配置阶段没有报出未声明的配置项或类型冲突。以 `.config` 为输入时，`generate_config.py` 会逐项核对配置。

## 模块选择

两个入口共享[模块模板](../build/gn/common/modules.gni)。归档以 `kernel`、`compat`、`arch/risc-v` 模块组为基础，另接中断、定时器、VFS 和 Shell。Trace、PM、LMS、Dynload、C++ 支持等由有效配置选择，可移除旧 `archive_extra_deps` 中重复的叶子标签。新增标准模块时，在所属模块组中登记依赖及 `:public` 即可。

`archive_extra_deps` 用于已映射到独立 GN 根目录的其它内核目标。扩展模块必须显式声明 `:public` 和目录同名目标。启用 POSIX 且未启用 musl 时，需显式添加 `//kernel/liteos_m/lib/posix` 并提供兼容的 libc。启用 musl 时由 musl 归档收录 POSIX。

## 从旧的 CMake 源码集成迁移

| 旧接口 | 新方式 |
|---|---|
| `add_subdirectory(kernel/liteos_m)` | `include(build/gn/archive/LiteOSMArchive.cmake)` 并链接 `liteos_m::gn_archive` |
| `EVOLVE_BOARD_DIR` + Board 契约 | 板级源码由产品自己的组件编译和链接，不再进入内核归档 |
| `EVOLVE_EXTRA_SOURCES` | 标准模块通过配置启用，其它树内目标通过 `--extra-deps` 或 `LITEOS_M_GN_EXTRA_DEPS` 添加，树外源码由产品编译 |
| `EVOLVE_EXCLUDE_SOURCES` | 标准模块通过配置关闭，额外目标从 `archive_extra_deps` 中移除 |
| `EVOLVE_MUSL_EXTRA_SOURCES` / 排除项 | `--musl-overlay` 的 `archive_musl_extra_sources` / `archive_musl_exclude_sources` |
| `EVOLVE_MUSL_DIR` | `--musl-dir` / `LITEOS_M_GN_MUSL_DIR` |
| `EVOLVE_LIBC_INCLUDE_DIRS` / `EVOLVE_LWIP_INCLUDE_DIRS` / `EVOLVE_SECUREC_INCLUDE_DIR` | 工具链 profile 的 `--includes` / `--musl-includes` |
| `EVOLVE_PUBLIC_DEFINES` | profile 的 `--defines` |
| `EVOLVE_MODULE_DISABLES` | 从 `.config` 中删除或写成 `LOSCFG_X=n` |
| `EVOLVE_DIVERGE_GUARD` | `generate_config.py` 校验符号和类型，取值范围由产品核对 |

旧路径的 `target_config.h` 不再是功能开关的唯一事实源：`.config` 同时生成 `effective.gni` 和配置头，GN 源选择与编译宏来自同一份输入。不要在板级目录里再保留一份生成的 `target_config.h`。

功能开关只写在 `.config`。已声明的布尔项接受 `y`、`1`、`n`、`0`。禁用项不会写入 GN 或配置头，整数 `0` 会保留。未声明的私有符号需要用 `--allow-unknown-symbol` 显式放行，其开关应写成 `y` 或 `n`，因为生成器会保留无类型符号的数值。该脚本不执行 Kconfig 的 `select` 推导，派生符号必须出现在输入文件里。

使用 `.config` 时，CMake 会跟踪 `LITEOS_M_GN_KCONFIG_ROOT` 下 `Kconfig*` 文件的增删改。默认根目录为内核仓。传入预生成的 `.gni` 时，调用方负责保持选源和配置头一致。

## 链接注意

`libliteos_m_musl.a` 不要使用 `--whole-archive`：其 `stdio/remove.o` 与 VFS 的 `remove()` 冲突，应让链接器按需提取成员。需要 whole-archive 收集 section 自注册代码时，只对 `libliteos_m.a` 使用。

启动入口、板级 trap/reset 向量和链接脚本属于产品，归档只提供内核对象。
