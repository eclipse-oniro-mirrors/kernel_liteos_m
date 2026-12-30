# 设备管理的电脑版测试。与打进应用安装包的是同一份源码（oneconnect/controller/management/），同一套源码两种构建。
#
#   oneconnect_device_tests        单元测试：设备列表模型、已接入设备记录、上报解析、设备特征的读取
#   oneconnect_device_e2e_tests    端到端：设备管理对真实的虚拟摄像头进程
#
# 构建与运行见同目录的 build.sh。前提：执行过 tools/fetch-third-party.sh；
# 端到端测试还需要协议核心的电脑版产物和虚拟摄像头，二者由 controller/core/build.sh --e2e 生成。
cmake_minimum_required(VERSION 3.16)
project(oneconnect_device_pc_tests CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(ONECONNECT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(CORE_DIR "${ONECONNECT_DIR}/controller/core")
set(DEVICE_DIR "${ONECONNECT_DIR}/controller/management")
set(THIRD_PARTY_DIR "${ONECONNECT_DIR}/third_party")

if(NOT EXISTS "${THIRD_PARTY_DIR}/googletest/CMakeLists.txt")
    message(FATAL_ERROR
        "third_party sources missing: run 'bash tools/fetch-third-party.sh' in oneconnect/ first")
endif()

enable_testing()
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
add_subdirectory("${THIRD_PARTY_DIR}/googletest" "${CMAKE_BINARY_DIR}/googletest-build" EXCLUDE_FROM_ALL)

# 设备管理自己解析 JSON（记录文件、设备上报），与协议核心一样直接编 cJSON 的源码。
add_library(oneconnect_app_json STATIC "${THIRD_PARTY_DIR}/cJSON/cJSON.c")
target_include_directories(oneconnect_app_json PUBLIC "${THIRD_PARTY_DIR}/cJSON")

# 单元测试不需要对端，也不需要设备管理的编排部分。
add_executable(oneconnect_device_tests
    device_list_model_test.cpp
    paired_device_store_test.cpp
    device_report_test.cpp
    voice_features_test.cpp
    "${DEVICE_DIR}/model/device_list_model.cpp"
    "${DEVICE_DIR}/controller/paired_device_store.cpp"
    "${DEVICE_DIR}/controller/device_report.cpp"
    "${DEVICE_DIR}/controller/voice_features.cpp")
target_include_directories(oneconnect_device_tests PRIVATE
    "${DEVICE_DIR}/model"
    "${DEVICE_DIR}/controller"
    "${CORE_DIR}/include")
target_link_libraries(oneconnect_device_tests PRIVATE oneconnect_app_json gtest_main)
add_test(NAME oneconnect_device COMMAND oneconnect_device_tests)

# 端到端：设备管理的编排对真实的虚拟摄像头进程。链接协议核心的电脑版产物，
# 摄像头夹具复用协议核心测试目录里的头文件。
set(CORE_BUILD_DIR "${CORE_DIR}/build/pc")
if(EXISTS "${CORE_BUILD_DIR}/liboneconnect_core.so")
    add_executable(oneconnect_device_e2e_tests
        device_controller_e2e_test.cpp
        "${DEVICE_DIR}/model/device_list_model.cpp"
        "${DEVICE_DIR}/controller/device_controller.cpp"
        "${DEVICE_DIR}/controller/paired_device_store.cpp"
        "${DEVICE_DIR}/controller/device_report.cpp"
        "${DEVICE_DIR}/controller/voice_features.cpp")
    target_include_directories(oneconnect_device_e2e_tests PRIVATE
        "${DEVICE_DIR}/model"
        "${DEVICE_DIR}/controller"
        "${CORE_DIR}/include"
        "${CORE_DIR}/tests/public")
    # 虚拟摄像头的位置：与 core/build.sh --e2e 的构建目录约定一致（oneconnect/build/virtual_camera）；
    # 环境变量 ONECONNECT_VC_BIN 可以改指别的位置。
    target_compile_definitions(oneconnect_device_e2e_tests PRIVATE
        ONECONNECT_VC_BIN_DEFAULT="${ONECONNECT_DIR}/build/virtual_camera/virtual_camera")
    add_library(oneconnect_core_prebuilt SHARED IMPORTED)
    set_target_properties(oneconnect_core_prebuilt PROPERTIES
        IMPORTED_LOCATION "${CORE_BUILD_DIR}/liboneconnect_core.so")
    target_link_libraries(oneconnect_device_e2e_tests PRIVATE
        oneconnect_core_prebuilt oneconnect_app_json gtest_main)
    add_test(NAME oneconnect_device_e2e COMMAND oneconnect_device_e2e_tests)
    set_tests_properties(oneconnect_device_e2e PROPERTIES LABELS e2e TIMEOUT 900)
else()
    message(STATUS "没有找到 ${CORE_BUILD_DIR}/liboneconnect_core.so，不生成设备管理的端到端测试（先按 core/README.md 构建协议核心）")
endif()
