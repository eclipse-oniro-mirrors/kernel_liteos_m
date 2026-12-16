# Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
#
# Redistribution and use in source and binary forms, with or without modification,
# are permitted provided that the following conditions are met:
#
# 1. Redistributions of source code must retain the above copyright notice, this list of
#    conditions and the following disclaimer.
#
# 2. Redistributions in binary form must reproduce the above copyright notice, this list
#    of conditions and the following disclaimer in the documentation and/or other materials
#    provided with the distribution.
#
# 3. Neither the name of the copyright holder nor the names of its contributors may be used
#    to endorse or promote products derived from this software without specific prior written
#    permission.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
# "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
# THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
# PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
# CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
# EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
# PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
# OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
# WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
# OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
# ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

# The module creates global imported targets and one archive per project.
# A repeated inclusion reuses them instead of defining the targets again.
include_guard(GLOBAL)

if(NOT EXISTS "${LITEOS_M_GN_CONFIG}" OR NOT EXISTS "${LITEOS_M_GN_TOOLCHAIN}")
    message(FATAL_ERROR "Set both LITEOS_M_GN_CONFIG and LITEOS_M_GN_TOOLCHAIN to existing files")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(LITEOS_M_GN_EXECUTABLE NAMES gn)
find_program(LITEOS_M_NINJA_EXECUTABLE NAMES ninja)
if(NOT LITEOS_M_GN_EXECUTABLE OR NOT LITEOS_M_NINJA_EXECUTABLE)
    message(FATAL_ERROR "The LiteOS-M archive requires GN and Ninja")
endif()
set(archive_dir "${CMAKE_CURRENT_BINARY_DIR}/archive")
set(archive_script "${CMAKE_CURRENT_LIST_DIR}/build_archive.py")
if(NOT EXISTS "${archive_script}")
    message(FATAL_ERROR "Initialize the LiteOS-M submodule before building the archive")
endif()
set(effective_config "${LITEOS_M_GN_CONFIG}")
set(toolchain_profile "${LITEOS_M_GN_TOOLCHAIN}")
set(config_dir "")
set(musl_enabled "${LITEOS_M_GN_MUSL}")
set(musl_args "")
if(LITEOS_M_GN_CONFIG MATCHES "(^|/|\\.)config$")
    set(config_dir "${CMAKE_CURRENT_BINARY_DIR}/config")
    set(config_args)
    set(config_generator "${CMAKE_CURRENT_LIST_DIR}/generate_config.py")
    if(LITEOS_M_GN_BOARD_HEADER)
        list(APPEND config_args --board-header "${LITEOS_M_GN_BOARD_HEADER}")
    endif()
    if(LITEOS_M_GN_KCONFIG_ROOT)
        get_filename_component(_symbol_root "${LITEOS_M_GN_KCONFIG_ROOT}" ABSOLUTE)
    else()
        get_filename_component(_symbol_root "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
    endif()
    foreach(_symbol ${LITEOS_M_GN_ALLOW_UNKNOWN_SYMBOLS})
        list(APPEND config_args --allow-unknown-symbol "${_symbol}")
    endforeach()
    # Track both changes to existing declarations and additions/removals in the scan.
    file(GLOB_RECURSE _kconfig_inputs CONFIGURE_DEPENDS "${_symbol_root}/Kconfig*")
    set(_config_inputs "${config_generator}" ${_kconfig_inputs})
    if(LITEOS_M_GN_BOARD_HEADER)
        list(APPEND _config_inputs "${LITEOS_M_GN_BOARD_HEADER}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_config_inputs})
    execute_process(COMMAND "${Python3_EXECUTABLE}" "${config_generator}"
        --config "${LITEOS_M_GN_CONFIG}" --output "${config_dir}"
        --toolchain "${toolchain_profile}" --kconfig-root "${_symbol_root}" ${config_args}
        RESULT_VARIABLE config_result)
    if(NOT config_result STREQUAL "0")
        message(FATAL_ERROR "Could not generate LiteOS-M product configuration")
    endif()
    set(effective_config "${config_dir}/effective.gni")
    set(toolchain_profile "${config_dir}/toolchain.json")
    file(STRINGS "${config_dir}/liteos_asm_config.h" musl_enabled
        REGEX "^#define LOSCFG_LIBC_MUSL ")
endif()

# Check the effective GN assignments for both configuration input formats.
# Keep the architecture symbols in sync with BUILD.gn.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${LITEOS_M_GN_CONFIG}")
file(READ "${effective_config}" _effective_gn)
set(_gn_true "[ \t\r\n]*=[ \t\r\n]*true[ \t\r]*(#[^\n]*)?(\n|$)")
if(NOT _effective_gn MATCHES "(^|\n)[ \t]*LOSCFG_ARCH_RISCV32${_gn_true}")
    message(FATAL_ERROR "The LiteOS-M archive requires LOSCFG_ARCH_RISCV32 = true")
endif()
if(_effective_gn MATCHES
        "(^|\n)[ \t]*LOSCFG_ARCH_(ARM|ARM_AARCH32|ARM_AARCH64|ARM_CORTEX_M|CSKY|XTENSA)${_gn_true}")
    message(FATAL_ERROR "The RV32 archive cannot be combined with another architecture")
endif()
if(LITEOS_M_GN_ARCH AND NOT LITEOS_M_GN_ARCH STREQUAL "risc-v")
    message(FATAL_ERROR "LITEOS_M_GN_ARCH='${LITEOS_M_GN_ARCH}' does not match "
        "the effective configuration ('risc-v')")
endif()
set(LITEOS_M_GN_ARCH "risc-v")
unset(_effective_gn)
unset(_gn_true)

# Validate both pre-generated and .config-derived profiles before staging GN.
set(_check_toolchain "${CMAKE_CURRENT_LIST_DIR}/check_toolchain.py")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${LITEOS_M_GN_TOOLCHAIN}" "${_check_toolchain}" "${CMAKE_CURRENT_LIST_DIR}/generate_toolchain.py")
set(_check_args "")
if(musl_enabled)
    list(APPEND _check_args --musl)
endif()
if(LITEOS_M_GN_MATCH_CMAKE_TOOLS)
    list(APPEND _check_args "--cc=${CMAKE_C_COMPILER}" "--asm=${CMAKE_ASM_COMPILER}" "--ar=${CMAKE_AR}")
endif()
execute_process(COMMAND "${Python3_EXECUTABLE}" "${_check_toolchain}" "${toolchain_profile}"
    ${_check_args} "--board-flags=${LITEOS_M_GN_BOARD_FLAGS}"
    "--board-asm-flags=${LITEOS_M_GN_BOARD_ASM_FLAGS}" "--link-flags=${LITEOS_M_GN_LINK_FLAGS}"
    RESULT_VARIABLE _check_result)
if(NOT _check_result STREQUAL "0")
    message(FATAL_ERROR "Invalid LiteOS-M toolchain profile: ${toolchain_profile}")
endif()

# Product extension point: kernel modules the product adds to the archive.
set(extra_args "")
if(LITEOS_M_GN_EXTRA_DEPS)
    if(NOT EXISTS "${LITEOS_M_GN_EXTRA_DEPS}")
        message(FATAL_ERROR "LITEOS_M_GN_EXTRA_DEPS does not exist: ${LITEOS_M_GN_EXTRA_DEPS}")
    endif()
    set(extra_args --extra-deps "${LITEOS_M_GN_EXTRA_DEPS}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${LITEOS_M_GN_EXTRA_DEPS}")
endif()

set(archive "${archive_dir}/out/obj/libliteos_m.a")
set(archives "${archive}")
if(musl_enabled)
    if(NOT EXISTS "${LITEOS_M_GN_MUSL_DIR}/porting/liteos_m/kernel/musl.gni")
        message(FATAL_ERROR "Set LITEOS_M_GN_MUSL_DIR to the OpenHarmony musl checkout for LOSCFG_LIBC_MUSL")
    endif()
    set(musl_args --musl-dir "${LITEOS_M_GN_MUSL_DIR}")
    set(musl_archive "${archive_dir}/out/obj/libliteos_m_musl.a")
    list(APPEND archives "${musl_archive}")
endif()
if(LITEOS_M_GN_MUSL_OVERLAY)
    if(NOT musl_enabled OR NOT EXISTS "${LITEOS_M_GN_MUSL_OVERLAY}")
        message(FATAL_ERROR "LITEOS_M_GN_MUSL_OVERLAY requires musl and an existing GN file")
    endif()
    list(APPEND musl_args --musl-overlay "${LITEOS_M_GN_MUSL_OVERLAY}")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/LiteOSMHeaders.cmake")
add_custom_target(liteos_m_gn_archive ALL
    COMMAND "${Python3_EXECUTABLE}" "${archive_script}"
        --gn "${LITEOS_M_GN_EXECUTABLE}" --ninja "${LITEOS_M_NINJA_EXECUTABLE}"
        --config "${effective_config}" --toolchain "${toolchain_profile}"
        --public-headers "${LITEOS_M_GN_PUBLIC_HEADER_DIR}"
        --build-dir "${archive_dir}" ${musl_args} ${extra_args}
    BYPRODUCTS ${archives}
    VERBATIM)
add_library(liteos_m::gn_archive STATIC IMPORTED GLOBAL)
set_target_properties(liteos_m::gn_archive PROPERTIES IMPORTED_LOCATION "${archive}")
add_dependencies(liteos_m::gn_archive liteos_m_gn_archive)
add_library(liteos_m::gn_port INTERFACE IMPORTED GLOBAL)
set(_include_dirs "${LITEOS_M_GN_PUBLIC_INCLUDE_DIRS}")
set(_port_dirs "${LITEOS_M_GN_PORT_INCLUDE_DIRS}")
if(config_dir)
    list(INSERT _include_dirs 0 "${config_dir}")
    list(INSERT _port_dirs 0 "${config_dir}")
endif()
set_target_properties(liteos_m::gn_archive PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${_include_dirs}")
set_target_properties(liteos_m::gn_port PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${_port_dirs}"
    INTERFACE_LINK_LIBRARIES liteos_m::gn_archive)
unset(_port_dirs)
unset(_include_dirs)
if(musl_enabled)
    add_library(liteos_m::gn_musl STATIC IMPORTED GLOBAL)
    set_target_properties(liteos_m::gn_musl PROPERTIES IMPORTED_LOCATION "${musl_archive}")
    add_dependencies(liteos_m::gn_musl liteos_m_gn_archive)
endif()
