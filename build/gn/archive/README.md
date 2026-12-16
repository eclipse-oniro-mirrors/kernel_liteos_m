# Kernel archive for external builds

Run `build_archive.py --config <effective.gni> --toolchain <profile.json> --build-dir <dir>` to generate `<dir>/out/obj/libliteos_m.a`. Pass `--gn` and `--ninja` to select the host tools explicitly.

The standalone GN root uses the [shared module templates](../common/modules.gni) and the native `arch/risc-v`, `kernel` and `compat` groups. It also builds the interrupt and timer drivers, VFS and Shell according to their GN rules. The product provides the compiler profile, board port and final firmware link.

## Configuration input

The CMake input `LITEOS_M_GN_CONFIG` accepts either the effective GN file or a product `.config`. The CMake module detects a `.config` by its file name and runs `generate_config.py`, which writes `effective.gni`, `liteos_asm_config.h`, and `target_config.h` from the same input. The direct command-line interface accepts an effective `.gni` only. The generated `cc`, `asm`, `musl_cc` and `musl_asm` commands force-include `liteos_asm_config.h`, so every source sees the configuration from its first line.

`generate_config.py` validates every enabled `LOSCFG_*` symbol against the Kconfig tree (default: this checkout, override with `--kconfig-root`). A symbol that Kconfig does not declare fails the configure step instead of silently becoming a define. Board-local or vendor symbols that are not in Kconfig must be listed explicitly with `--allow-unknown-symbol LOSCFG_NAME` (CMake: `LITEOS_M_GN_ALLOW_UNKNOWN_SYMBOLS`). CMake users with a board Kconfig tree pass it with `LITEOS_M_GN_KCONFIG_ROOT`.

For `.config` inputs, the generator checks declared types before writing GN and compiler definitions.

| Kconfig declaration | Accepted input | Generated values |
|---|---|---|
| `bool`, `tristate` | `y` or `1`, `n` or `0` | Enabled options emit GN `true` and C/ASM `1`. Disabled options are omitted from both outputs because GN uses `defined()`. Module mode `m` is unsupported. |
| `int`, `hex` | Decimal or `0x` integers, nonnegative for `hex` | GN uses decimal. C/ASM keeps the literal, including zero. |
| `string` | Double-quoted text without escapes, `$` or control characters | Quoted text in both outputs. |

Used symbols with missing or conflicting type declarations fail configuration. An allowlisted, undeclared symbol has no type information, so use `y`/`n` for switches. Numeric `0` and `1` stay integers for such symbols. The generator does not evaluate `select`, `depends on`, defaults or ranges. Include all required derived values in the input.

CMake watches the contents and membership of `Kconfig*` files recursively under the selected root. Adding, deleting or editing one revalidates the configuration on the next build. Unchanged generated files keep their timestamps. Pre-generated `.gni` inputs bypass this conversion and validation.

## Product extensions

The effective configuration selects the standard kernel modules, including Trace, PM, LMS, Dynload and C++ support. The archive follows `kernel/extended/BUILD.gn` and each module's `module_switch`. Remove redundant leaf labels from older product lists. Including an optional module in the graph still requires the product to supply its platform dependencies.

Use `--extra-deps` (CMake `LITEOS_M_GN_EXTRA_DEPS`) for additional in-tree targets outside the standard groups. For example, `LOSCFG_POSIX_API` without musl requires this file and a compatible libc supplied by the product.

```gn
# product-extra-deps.gni
archive_extra_deps = [ "//kernel/liteos_m/lib/posix" ]
```

With musl enabled, leave POSIX in `libliteos_m_musl.a` and omit it from `archive_extra_deps`.

Each entry must name a directory target under `//kernel/liteos_m/` in the staged tree. The standalone entry does not run OpenHarmony's discovery scripts. Provide an explicit `config("public")` for each `kernel_module` directory, even if empty, and a directory-named target or alias. FatFs and LittleFS require third-party imports that are not staged here.

Board-specific sources, drivers, and the entry point stay in the product and are compiled by the product's own build.

## CMake integration

Include `LiteOSMArchive.cmake` once from a dedicated CMake directory so its `config/` and `archive/` outputs are isolated. The module guards itself with `include_guard(GLOBAL)`: a repeated inclusion from any directory reuses the targets of the first one. Set the product inputs before including it:

```cmake
set(LITEOS_M_GN_CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/board.config")
set(LITEOS_M_GN_BOARD_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/board_config.h")
set(LITEOS_M_GN_TOOLCHAIN "${CMAKE_CURRENT_BINARY_DIR}/product-toolchain.json")
# Optional: kernel modules beyond the built-in set.
set(LITEOS_M_GN_EXTRA_DEPS "${CMAKE_CURRENT_SOURCE_DIR}/product-extra-deps.gni")
include("${liteos_m_dir}/build/gn/archive/LiteOSMArchive.cmake")
```

The module invokes `generate_config.py` for `.config` inputs and exposes `liteos_m::gn_archive`. Its usage requirements include the generated header directory and the kernel header paths exported by `LiteOSMHeaders.cmake`. If the configuration defines `LOSCFG_LIBC_MUSL`, set `LITEOS_M_GN_MUSL_DIR` to the musl checkout. `LITEOS_M_GN_MUSL_OVERLAY` can point to a product overlay. The module then also exposes `liteos_m::gn_musl`. The board header is optional and is included by the generated `config/target_config.h` when supplied.

CMake checks the effective configuration during its configure step: it requires `LOSCFG_ARCH_RISCV32 = true` and rejects configurations that also enable ARM, C-SKY or Xtensa, then compares the result with `LITEOS_M_GN_ARCH` when that variable is set. GN repeats the RV32 check at `gn gen`; other architectures are not supported yet.

### Header interfaces

Standalone GN and `LiteOSMHeaders.cmake` read the ordered [RV32 header list](../common/rv32_headers.txt). Each line gives the scope (`public` or `port`) and a directory relative to the kernel checkout. Include the CMake module directly when preparing a profile that needs specific include precedence. The imported targets prepend the generated configuration directory for `.config` inputs.

| Consumer | CMake target | Source directories |
|---|---|---|
| Application | `liteos_m::gn_archive` | `LITEOS_M_GN_PUBLIC_INCLUDE_DIRS` |
| Board or OSAL | `liteos_m::gn_port` | `LITEOS_M_GN_PORT_INCLUDE_DIRS` includes the public paths and `kernel/base/include` in list order. This target links `liteos_m::gn_archive` transitively. |
| musl and POSIX | `liteos_m::gn_musl` | No private directories exported. Put them in `musl_cc` and `musl_asm`. |

Use `target_link_libraries(board PRIVATE liteos_m::gn_port)` to keep private directories out of downstream targets. `LITEOS_M_GN_PORT_ONLY_INCLUDE_DIRS` contains just the additional directories for products that already export the public interface. `kernel/extended/include` is internal to the kernel graph. The native `kernel/extended:public` config supplies it to kernel modules, not to applications or board ports.

`los_task.h` includes `los_percpu_pri.h` for `LOS_CHECK_SCHEDULE`. To avoid publishing all of `kernel/base/include`, CMake prepares a single forwarding header in the build directory at configure time. `LITEOS_M_GN_PUBLIC_INCLUDE_DIRS` includes that output directory. Direct `build_archive.py` users must add `<build-dir>/public` to the application's include paths along with the `public` entries in the list. For parallel builds, run `build_archive.py --headers-only --public-headers <build-dir>/public` before compiling applications. The forwarding header still exposes the transitive per-CPU types. Keep product compatibility headers in the product's own include list.

Products with a pre-generated `.gni` and compiler headers can pass the `.gni` instead. For that path, set `LITEOS_M_GN_MUSL=ON` when the GN configuration enables musl. GN checks that the configured option agrees with the selected musl checkout. The direct `build_archive.py --config <effective.gni> --toolchain <profile.json> --build-dir <dir>` interface is also available.

## Toolchain profile and effective configuration

The profile has three required fields. `cc` and `asm` are JSON arrays containing an absolute compiler executable and its flags, including absolute include paths, the target ISA and ABI, and the generated C/ASM configuration headers. `ar` is the absolute archiver path. Kernel sources include `securec.h` and rely on `PATH_MAX` from the libc headers, so the include paths of the profile must provide the product's `bounds_checking_function/include` directory and libc headers. GN adds the module's defines, include directories, and C or assembly flags to these commands. Set `file_id_define` to a C identifier (for example `THIS_FILE_ID`) to add a file ID macro to every compile. The value is the uppercase source file name with punctuation replaced by underscores.

Products can supply an existing profile or generate one from their build settings:

```sh
python3 build/gn/archive/generate_toolchain.py --output "$profile" \
  --cc "$cc" --asm "$asm" --ar "$ar" \
  --includes="$includes" --defines="$defines" --flags="$flags"
```

List options accept semicolon-separated values so CMake can pass its lists directly. Quote each list as a single shell argument. Flag lists expand `SHELL:` entries in place. `--c-flags` applies to C only, and `--kernel-flags` applies to kernel C and assembly. With `--musl`, the generator adds companion commands using the same compilers. Pass product-specific private headers and flags as `--musl-includes` and `--musl-flags`. Musl private headers are searched before common include directories. For fully independent compiler commands, supply the JSON arrays directly.

### Toolchain checks

CMake checks both configuration formats at configure time. `build_archive.py` also checks executable paths and the active profile commands before `gn gen`. The last explicit `--target`/`-target`, `-march`, `-mabi` and `-mcpu` values must agree exactly wherever present. The checker rejects non-RV32 targets and obvious ISA/ABI conflicts. If any command specifies `-march`, `-mabi` or `-mcpu`, every active archive compiler command must include that option. GN module flags cannot change the profile's target options.

Before including `LiteOSMArchive.cmake`, products can set `LITEOS_M_GN_BOARD_FLAGS`, `LITEOS_M_GN_BOARD_ASM_FLAGS` and `LITEOS_M_GN_LINK_FLAGS` to ordered CMake lists of driver arguments. Set `LITEOS_M_GN_MATCH_CMAKE_TOOLS=ON` to check the compiler and archiver paths against the configured CMake tools when cross-compiling. Leave this off for a host CMake project driving a separate cross-toolchain.

These checks inspect explicit options. They do not expand response files, query implicit compiler defaults or verify the ABI of prebuilt libraries. Products remain responsible for checking the final link and runtime compatibility.

Generate `effective.gni` and the compile-time headers from the same effective product configuration. The GN files use `defined(LOSCFG_...)` for boolean gates, so omit disabled symbols. Set `LOSCFG_USING_BOARD_RESET_VECTOR` when the product provides its reset entry and stacks. Use a separate build directory for each board and toolchain profile.

When `LOSCFG_LIBC_MUSL` is enabled, pass `--musl-dir <checkout>`. The entry builds `libliteos_m_musl.a` alongside `libliteos_m.a`, using the RV32 libc and libm source lists from the musl checkout and the kernel's `lib/posix/BUILD.gn` gates. Supply `musl_cc` and `musl_asm` in the profile for these sources. Use the same ISA and ABI as the kernel and keep the musl private include paths and flags in these two commands. The commands must expose the product's effective configuration as needed by the C and assembly sources. Do not link `libliteos_m_musl.a` with `--whole-archive`: its `remove()` collides with the VFS implementation, so let the linker extract members lazily.

`--musl-overlay <file.gni>` accepts optional `archive_musl_extra_sources` and `archive_musl_exclude_sources` lists. Use paths under `//third_party/musl/` to add product-specific sources or remove ones already supplied by the product.

## Architecture support

The entry supports the generic RV32 port. GN rejects the Nuclei DemoSoC variant, which needs a separate SDK. The standalone entry sets `liteos_external_abi` so the native RISC-V `:public` config exports headers without overriding the product’s `-march` and `-mabi`. Keep the ISA and ABI consistent across the profile, board objects and linker.

This entry builds RV32 only. Porting it to another architecture requires adding the architecture's target dependencies in `BUILD.gn`, an ordered header list and corresponding architecture and toolchain checks.
