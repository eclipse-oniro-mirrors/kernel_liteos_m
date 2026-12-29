cmake_minimum_required(VERSION 3.5.0)
project(hub_process)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 产物 libhub_process.so：改权限、启动/停止 Agent 进程
add_library(hub_process SHARED hub_process.cpp)
target_link_libraries(hub_process PUBLIC libace_napi.z.so)

# OneConnect 设备接入的原生桥 liboneconnect_napi.so（发现、配对、移除设备）。
# 源码和它的 CMake 在与 smart_hub 同级的 oneconnect/controller/ohos_standard/ 下，说明见 oneconnect/README.md。
# 协议核心的库 liboneconnect_core.so 由 oneconnect/tools/build-core-arm64.sh 生成，放在本应用的
# entry/libs/arm64-v8a 下（构建前先运行那个脚本，见 README.md 的「从源码到设备」）。
set(ONECONNECT_CORE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../libs/arm64-v8a")
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../oneconnect/controller/ohos_standard" oneconnect-bridge)
