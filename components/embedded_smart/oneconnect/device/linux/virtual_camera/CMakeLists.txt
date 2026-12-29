# 虚拟摄像头：OneConnect 官方设备侧组件（communication_iot_connect）的
# Linux/Wi-Fi 单模构建，外加一个把 SDK 当「Wi-Fi 单模瘦设备」跑起来的小程序。
#
# 只在 WSL（Ubuntu-22.04）里构建。用法见 README.md；一键自检：
#   bash device/linux/virtual_camera/tools/check_discovery.sh
cmake_minimum_required(VERSION 3.16)
project(virtual_camera C)

set(CMAKE_C_STANDARD 11)

get_filename_component(VC_ONECONNECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
set(VC_THIRD_PARTY "${VC_ONECONNECT_ROOT}/third_party")

# 上游 communication_iot_connect 共享克隆（只读）。构建时整个源码树复制到
# build/iot_connect_src，补丁套在副本上，共享克隆保持原样。
# 路径经环境变量 VC_SDK_SRC 或 -DVC_SDK_SRC= 传入，不内置任何机器的绝对路径。
set(VC_SDK_SRC "" CACHE PATH "communication_iot_connect 上游克隆（只读）")
if(NOT VC_SDK_SRC AND DEFINED ENV{VC_SDK_SRC})
    set(VC_SDK_SRC "$ENV{VC_SDK_SRC}")
endif()
if(NOT EXISTS "${VC_SDK_SRC}/CMakeLists.txt")
    message(FATAL_ERROR
        "找不到上游 SDK：'${VC_SDK_SRC}'。"
        "用环境变量 VC_SDK_SRC 或 -DVC_SDK_SRC=<communication_iot_connect 路径> 指定。")
endif()
if(NOT EXISTS "${VC_THIRD_PARTY}/mbedtls/include")
    message(FATAL_ERROR
        "第三方源码缺失：先在 WSL 里执行 bash tools/fetch-third-party.sh")
endif()

# ---------------------------------------------------------------------------
# 第三方依赖：mbedtls、cJSON、bounds_checking_function（securec）
# 版本与 OpenHarmony-5.1.0-Release 分支所用一致，由 tools/fetch-third-party.sh 拉取。
# cJSON 与 securec 直接编译（源文件清单与官方 BUILD.gn/libsec_src.gni 一致）。
# ---------------------------------------------------------------------------
add_library(vc_cjson STATIC "${VC_THIRD_PARTY}/cJSON/cJSON.c")
target_include_directories(vc_cjson PUBLIC "${VC_THIRD_PARTY}/cJSON")

file(GLOB VC_SECUREC_SRC "${VC_THIRD_PARTY}/bounds_checking_function/src/*.c")
add_library(vc_securec STATIC ${VC_SECUREC_SRC})
target_include_directories(vc_securec PUBLIC
    "${VC_THIRD_PARTY}/bounds_checking_function/include")

find_package(Threads REQUIRED)

# mbedtls 顶层 CMake 强依赖 framework 子模块（本克隆未包含，见其 .gitmodules），
# 因此按其官方说明直接构建 library/ 子目录（该 CMakeLists 支持被父工程直接
# 包含，GEN_FILES 缺省时使用仓内已生成的 error.c 等）。直接包含时缺了顶层
# CMakeLists 里的 link_to_source 帮助函数，这里原样补上（生成目录内的软链）。
# 注意：OpenHarmony 的 mbedtls 副本已被改成包含 securec.h（platform_util.c
# 用 memset_s），所以 mbed* 目标也要拿到 securec 的头文件与实现。
set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
set(MBEDTLS_DIR "${VC_THIRD_PARTY}/mbedtls")
function(link_to_source base_name)
    set(link "${CMAKE_CURRENT_BINARY_DIR}/${base_name}")
    set(target "${CMAKE_CURRENT_SOURCE_DIR}/${base_name}")
    if (EXISTS ${target} AND NOT EXISTS ${link})
        if (CMAKE_HOST_UNIX)
            execute_process(COMMAND ln -s ${target} ${link}
                RESULT_VARIABLE result
                ERROR_VARIABLE output)
            if (NOT ${result} EQUAL 0)
                message(FATAL_ERROR "Could not create symbolic link for: ${target} --> ${output}")
            endif()
        else()
            message(FATAL_ERROR "本工程只支持在 WSL（Unix）里构建")
        endif()
    endif()
endfunction()
add_subdirectory("${VC_THIRD_PARTY}/mbedtls/library" "${CMAKE_BINARY_DIR}/third_party/mbedtls")
foreach(vc_mbed_tgt IN ITEMS mbedcrypto mbedx509 mbedtls)
    target_include_directories(${vc_mbed_tgt} PRIVATE
        "${VC_THIRD_PARTY}/bounds_checking_function/include"
        "${VC_THIRD_PARTY}/mbedtls/port/config/compat_posix")
    target_link_libraries(${vc_mbed_tgt} PRIVATE vc_securec)
endforeach()
# OpenHarmony 的 mbedtls 副本与其自带的 library/CMakeLists.txt（上游 3.6 原样）
# 有源文件出入（对比官方 BUILD.gn 的 MBEDTLS_SOURCES）：
#   少了 alignment.c/common.c/psa_crypto_driver_wrappers.c，
#   多了 psa_crypto_driver_wrappers_no_static.c（官方 BUILD.gn 不编它，且它与
#   wrappers.c 大量同名定义，两件都编会撞符号）。
# 这里按官方 BUILD.gn 的清单补齐、剔除多余的。
get_target_property(vc_mbed_srcs mbedcrypto SOURCES)
list(FILTER vc_mbed_srcs EXCLUDE REGEX "psa_crypto_driver_wrappers_no_static\\.c$")
set_property(TARGET mbedcrypto PROPERTY SOURCES ${vc_mbed_srcs})
target_sources(mbedcrypto PRIVATE
    "${VC_THIRD_PARTY}/mbedtls/library/alignment.c"
    "${VC_THIRD_PARTY}/mbedtls/library/common.c"
    "${VC_THIRD_PARTY}/mbedtls/library/psa_crypto_driver_wrappers.c"
)
# 默认配置没有打开 SDK 加密适配层需要的 MBEDTLS_CCM_C，用自定义配置文件启用
set(VC_MBEDTLS_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
foreach(vc_mbed_tgt IN ITEMS mbedcrypto mbedx509 mbedtls)
    target_include_directories(${vc_mbed_tgt} PRIVATE "${VC_MBEDTLS_CONFIG_DIR}")
    target_compile_definitions(${vc_mbed_tgt} PRIVATE
        MBEDTLS_CONFIG_FILE="vc_mbedtls_config.h")
endforeach()

# ---------------------------------------------------------------------------
# 上游 SDK 副本：configure 阶段复制源码树并套用 device/linux/virtual_camera/patches/ 补丁
# ---------------------------------------------------------------------------
set(VC_SDK_COPY "${CMAKE_BINARY_DIR}/iot_connect_src")
execute_process(
    COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/cmake/prepare_sdk.sh"
            "${VC_SDK_SRC}" "${VC_SDK_COPY}" "${CMAKE_CURRENT_SOURCE_DIR}/patches"
    RESULT_VARIABLE vc_prepare_result)
if(NOT vc_prepare_result EQUAL 0)
    message(FATAL_ERROR "准备 SDK 副本失败（复制或补丁未套上）")
endif()

# SDK 的 option() 默认值：Wi-Fi 单模（蓝牙、星闪关闭），Linux 平台。
# 普通 set() 会遮蔽 option() 写入缓存的默认值，因此子目录里读到的是这里的值。
set(TARGET_PLATFORM "linux")
set(ENABLE_WIFI ON)
set(ENABLE_BLE OFF)
set(ENABLE_SLE OFF)
# SDK 通过这两个变量找 mbedtls/cJSON 头文件（选项注入路径，不改上游文件）
set(IOTC_INC_MBEDTLS "${VC_THIRD_PARTY}/mbedtls/include;${VC_THIRD_PARTY}/mbedtls/library")
set(IOTC_INC_CJSON "${VC_THIRD_PARTY}/cJSON")
# securec.h 的头文件路径由本工程注入（官方 GN 构建由系统全局提供）
set(IOTC_INC_LIST "${VC_THIRD_PARTY}/bounds_checking_function/include")

add_subdirectory("${VC_SDK_COPY}" "${CMAKE_BINARY_DIR}/iot_connect_build")

# SDK 目标也要同一份 mbedtls 配置视角（AES-CCM 的头文件与符号解析一致）
target_include_directories(OHOS_IOT_DEVICE PRIVATE "${VC_MBEDTLS_CONFIG_DIR}")
target_compile_definitions(OHOS_IOT_DEVICE PRIVATE MBEDTLS_CONFIG_FILE="vc_mbedtls_config.h")

# ---------------------------------------------------------------------------
# 虚拟摄像头程序本体
# ---------------------------------------------------------------------------
# 取图接口返回的抓拍图：src/snapshot.jpg（tools/make_snapshot.py 生成）在配置阶段转成 C 数组
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS src/snapshot.jpg)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/src/snapshot.jpg" VC_SNAPSHOT_HEX HEX)
string(REGEX REPLACE "([0-9a-fA-F][0-9a-fA-F])" "0x\\1," VC_SNAPSHOT_BYTES "${VC_SNAPSHOT_HEX}")
string(REGEX REPLACE "((0x[0-9a-fA-F][0-9a-fA-F],){16})" "\\1\n    " VC_SNAPSHOT_BYTES "${VC_SNAPSHOT_BYTES}")
configure_file(src/snapshot_image.c.in "${CMAKE_CURRENT_BINARY_DIR}/snapshot_image.c" @ONLY)
# 音频上行送出的录音：src/uplink.pcm（16 kHz、16 位、单声道的固定一段，测试与联调用）
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS src/uplink.pcm)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/src/uplink.pcm" VC_UPLINK_HEX HEX)
string(REGEX REPLACE "([0-9a-fA-F][0-9a-fA-F])" "0x\\1," VC_UPLINK_BYTES "${VC_UPLINK_HEX}")
string(REGEX REPLACE "((0x[0-9a-fA-F][0-9a-fA-F],){16})" "\\1\n    " VC_UPLINK_BYTES "${VC_UPLINK_BYTES}")
configure_file(src/uplink_audio.c.in "${CMAKE_CURRENT_BINARY_DIR}/uplink_audio.c" @ONLY)
add_executable(virtual_camera
    src/virtual_camera_main.c
    src/snapshot_server.c
    "${CMAKE_CURRENT_BINARY_DIR}/snapshot_image.c"
    "${CMAKE_CURRENT_BINARY_DIR}/uplink_audio.c"
)
target_include_directories(virtual_camera PRIVATE
    "${VC_SDK_COPY}/interfaces/kits/common"
    "${VC_SDK_COPY}/interfaces/kits/oh_connect"
    "${VC_THIRD_PARTY}/bounds_checking_function/include"
    "${VC_THIRD_PARTY}/cJSON"
    # 取图接口校验请求方时，要读设备侧组件保存的配对凭据（DevSvcProxyGetAuthInfo）并用 SDK
    # 同一份 mbedtls 算令牌：直接沿用 SDK 目标自己的头文件路径和 mbedtls 配置，不另抄一份清单。
    $<TARGET_PROPERTY:OHOS_IOT_DEVICE,INCLUDE_DIRECTORIES>
)
target_compile_definitions(virtual_camera PRIVATE MBEDTLS_CONFIG_FILE="vc_mbedtls_config.h")
# SDK 的 .so 只声明对第三方库符号的引用（上游构建由集成方注入链接路径），
# 这里在最终可执行程序里补齐静态库，加载时符号得以解析。
target_link_libraries(virtual_camera PRIVATE
    OHOS_IOT_DEVICE
    mbedtls mbedx509 mbedcrypto
    vc_cjson vc_securec
    Threads::Threads
)
target_compile_options(virtual_camera PRIVATE -Wall)
