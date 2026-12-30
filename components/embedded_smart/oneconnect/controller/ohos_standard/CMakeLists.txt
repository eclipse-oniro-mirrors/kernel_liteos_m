# OneConnect 的原生桥 liboneconnect_napi.so：OpenHarmony 应用（ArkTS）与设备管理之间。
# 由应用的 CMakeLists.txt 经 add_subdirectory 引入，hvigor 用 OpenHarmony 的 arm64 工具链驱动。
#
# 这里的设备管理源码（oneconnect/controller/management/）与电脑版测试（oneconnect/tests/pc/）是同一份，两种构建。
cmake_minimum_required(VERSION 3.16)
project(oneconnect_napi C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(ONECONNECT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(CORE_DIR "${ONECONNECT_DIR}/controller/core")
set(DEVICE_DIR "${ONECONNECT_DIR}/controller/management")
set(THIRD_PARTY_DIR "${ONECONNECT_DIR}/third_party")
# 协议核心按预先编译好的库引入，由 tools/build-core-arm64.sh 生成。应用把这个库放进自己的
# 安装包，所以由应用的构建指出它放在哪里（ONECONNECT_CORE_DIR）；没有指定时用本组件构建目录里的那一份。
# 这里不用 set(... CACHE)：在全新配置下，那样写会把应用的构建给出的值去掉，换成默认值。
if(NOT DEFINED ONECONNECT_CORE_DIR)
    set(ONECONNECT_CORE_DIR "${ONECONNECT_DIR}/controller/core/build/ohos-arm64")
endif()

if(NOT EXISTS "${ONECONNECT_CORE_DIR}/liboneconnect_core.so")
    message(FATAL_ERROR
        "${ONECONNECT_CORE_DIR}/liboneconnect_core.so 不存在：先在 oneconnect/ 目录下执行 "
        "bash tools/build-core-arm64.sh <这个库要放入的目录>")
endif()

# 设备管理自己解析 JSON（已接入设备记录、设备上报），与协议核心一样直接编 cJSON 的源码。
add_library(oneconnect_napi SHARED
    oneconnect_napi.cpp
    ${DEVICE_DIR}/model/device_list_model.cpp
    ${DEVICE_DIR}/controller/device_controller.cpp
    ${DEVICE_DIR}/controller/paired_device_store.cpp
    ${DEVICE_DIR}/controller/device_report.cpp
    ${DEVICE_DIR}/controller/voice_features.cpp
    ${THIRD_PARTY_DIR}/cJSON/cJSON.c)

target_include_directories(oneconnect_napi PRIVATE
    ${DEVICE_DIR}/model
    ${DEVICE_DIR}/controller
    ${THIRD_PARTY_DIR}/cJSON
    ${CORE_DIR}/include)

# 协议核心按预先编译好的库引入：arm64 版由 tools/build-core-arm64.sh 生成，位置见上面的 ONECONNECT_CORE_DIR。
add_library(oneconnect_core_prebuilt SHARED IMPORTED)
set_target_properties(oneconnect_core_prebuilt PROPERTIES
    IMPORTED_LOCATION ${ONECONNECT_CORE_DIR}/liboneconnect_core.so)

target_link_libraries(oneconnect_napi PRIVATE
    oneconnect_core_prebuilt
    libace_napi.z.so
    libhilog_ndk.z.so)
