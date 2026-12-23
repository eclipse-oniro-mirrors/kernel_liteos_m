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

include_guard(DIRECTORY)

# Available before profile generation as well as through the imported targets.
if(NOT LITEOS_M_GN_ARCH)
    set(LITEOS_M_GN_ARCH "risc-v" CACHE STRING "Architecture of the LiteOS-M GN archive")
endif()
if(NOT LITEOS_M_GN_ARCH STREQUAL "risc-v")
    message(FATAL_ERROR "LiteOS-M archive headers: unsupported architecture '${LITEOS_M_GN_ARCH}'")
endif()

get_filename_component(_liteos_header_root "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(_liteos_manifest "${CMAKE_CURRENT_LIST_DIR}/../common/rv32_headers.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_liteos_manifest}")
file(STRINGS "${_liteos_manifest}" _liteos_entries)
set(LITEOS_M_GN_PUBLIC_INCLUDE_DIRS "")
set(LITEOS_M_GN_PORT_ONLY_INCLUDE_DIRS "")
set(LITEOS_M_GN_PORT_INCLUDE_DIRS "")
foreach(_liteos_entry IN LISTS _liteos_entries)
    # Skip the license header (comment lines) and blank lines.
    if(_liteos_entry MATCHES "^#" OR _liteos_entry STREQUAL "")
        continue()
    endif()
    if(NOT _liteos_entry MATCHES "^(public|port) ([a-zA-Z0-9_/-]+)$")
        message(FATAL_ERROR "Invalid LiteOS-M header entry '${_liteos_entry}'")
    endif()
    set(_liteos_dir "${_liteos_header_root}/${CMAKE_MATCH_2}")
    if(NOT IS_DIRECTORY "${_liteos_dir}")
        message(FATAL_ERROR "LiteOS-M archive header directory is missing: ${_liteos_dir}")
    endif()
    if(CMAKE_MATCH_1 STREQUAL "public")
        list(APPEND LITEOS_M_GN_PUBLIC_INCLUDE_DIRS "${_liteos_dir}")
    else()
        list(APPEND LITEOS_M_GN_PORT_ONLY_INCLUDE_DIRS "${_liteos_dir}")
    endif()
    list(APPEND LITEOS_M_GN_PORT_INCLUDE_DIRS "${_liteos_dir}")
endforeach()

# Applications can compile in parallel with the archive. Prepare their one
# compatibility include at configure time, never in the source checkout.
set(LITEOS_M_GN_PUBLIC_HEADER_DIR "${CMAKE_CURRENT_BINARY_DIR}/liteos_m_public")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(_liteos_header_script "${CMAKE_CURRENT_LIST_DIR}/build_archive.py")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_liteos_header_script}")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${_liteos_header_script}"
    --headers-only --public-headers "${LITEOS_M_GN_PUBLIC_HEADER_DIR}" RESULT_VARIABLE _liteos_header_result)
if(NOT _liteos_header_result STREQUAL "0")
    message(FATAL_ERROR "Could not prepare LiteOS-M application headers")
endif()
unset(_liteos_header_script)
unset(_liteos_header_result)
list(APPEND LITEOS_M_GN_PUBLIC_INCLUDE_DIRS "${LITEOS_M_GN_PUBLIC_HEADER_DIR}")
unset(_liteos_dir)
unset(_liteos_entries)
unset(_liteos_header_root)
unset(_liteos_manifest)
