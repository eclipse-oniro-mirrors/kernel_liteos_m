# OneConnect 协议核心：电脑版与控制中枢 arm64 共用的构建。
# 移植说明见 docs/porting-notes.md；对外接口见 docs/api.md。
#
# 电脑版（在 WSL 里，从 controller/core/ 目录执行）：
#   cmake -S . -B build/pc -G Ninja -DCMAKE_BUILD_TYPE=Debug
#   cmake --build build/pc
#   ctest --test-dir build/pc --output-on-failure
# 一条命令完成以上三步：bash build.sh
#
# 控制中枢 arm64 版（在 Windows 上用 OpenHarmony NDK 工具链，见 cmake/ohos-arm64-init.cmake）：
#   cmake -S controller/core -B controller/core/build/ohos-arm64 -G Ninja \
#     -C controller/core/cmake/ohos-arm64-init.cmake
#   cmake --build controller/core/build/ohos-arm64

cmake_minimum_required(VERSION 3.16)

project(oneconnect_core LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_STANDARD 99)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

option(ONECONNECT_BUILD_TESTS "Build the public-interface tests (PC only)" ON)

get_filename_component(ONECONNECT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(THIRD_PARTY_DIR "${ONECONNECT_DIR}/third_party")
# 电脑版的端到端测试要运行虚拟摄像头，它的构建目录约定在组件根目录的 build/ 下
# （与 device/linux/virtual_camera/tools/check_discovery.sh 的约定一致）。
set(VC_BUILD_DIR "${ONECONNECT_DIR}/build/virtual_camera")

if(NOT EXISTS "${THIRD_PARTY_DIR}/libcoap/include/coap3/coap.h")
    message(FATAL_ERROR
        "third_party sources missing: run 'bash tools/fetch-third-party.sh' in oneconnect/ first")
endif()

# ---------------------------------------------------------------------------
# 第三方依赖：与官方组件在 OpenHarmony-5.1.0-Release 上的构建方式保持一致
# ---------------------------------------------------------------------------

# bounds_checking_function（libsec）：按上游 libsec_src.gni 的清单编。
add_library(iotc_libsec STATIC)
target_sources(iotc_libsec PRIVATE
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/fscanf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/fwscanf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/gets_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/memcpy_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/memmove_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/memset_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/scanf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/securecutil.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/secureinput_a.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/secureinput_w.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/secureprintoutput_a.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/secureprintoutput_w.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/snprintf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/sprintf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/sscanf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/strcat_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/strcpy_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/strncat_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/strncpy_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/strtok_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/swprintf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/swscanf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/vfscanf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/vfwscanf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/vscanf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/vsnprintf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/vsprintf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/vsscanf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/vswprintf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/vswscanf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/vwscanf_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/wcscat_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/wcscpy_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/wcsncat_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/wcsncpy_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/wcstok_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/wmemcpy_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/wmemmove_s.c"
    "${THIRD_PARTY_DIR}/bounds_checking_function/src/wscanf_s.c"
)
target_include_directories(iotc_libsec PUBLIC
    "${THIRD_PARTY_DIR}/bounds_checking_function/include")

# libcoap：按上游 third_party/libcoap 的 BUILD.gn 直接编源码清单（不用其自动配置）。
# 宏与 OH 构建有一处刻意偏离：不定义 COAP_SUPPORT_SOCKET_BROADCAST。
# 该宏会启用 OH 补丁里的「源地址=本机任一网卡地址即丢弃」防护
# （coap_session.c 的 is_loopback_packet）——真机部署（控制中枢与摄像头异机）下
# 该防护对控制端永不触发，但本仓库的 e2e 把虚拟摄像头与控制端跑在同一台
# WSL 机器上，上报源地址恰为本机地址，会被静默丢弃（事件 e2e 无法通过）。
# 关宏不改变控制端行为：本组件只用 libcoap 做单播（指令/会话/事件监听），
# 广播/多播能力无使用方；详见 docs/porting-notes.md 第 9 节。
add_library(iotc_libcoap STATIC)
target_sources(iotc_libcoap PRIVATE
    "${THIRD_PARTY_DIR}/libcoap/src/coap_address.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_async.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_block.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_cache.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_debug.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_dtls.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_event.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_io.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_layers.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_notls.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_netif.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_prng.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_session.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_tcp.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_time.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_encode.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_hashkey.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_mem.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_net.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_option.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_oscore.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_pdu.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_resource.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_str.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_subscribe.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_uri.c"
    "${THIRD_PARTY_DIR}/libcoap/src/coap_ws.c"
)
target_include_directories(iotc_libcoap PUBLIC "${THIRD_PARTY_DIR}/libcoap/include")
target_compile_definitions(iotc_libcoap PRIVATE
    COAP_USER_DEFAULT_PORT=5684
    _GNU_SOURCE
)
target_link_libraries(iotc_libcoap PRIVATE iotc_libsec)


# cJSON：单文件。
add_library(iotc_cjson STATIC "${THIRD_PARTY_DIR}/cJSON/cJSON.c")
target_include_directories(iotc_cjson PUBLIC "${THIRD_PARTY_DIR}/cJSON")

# mbedtls：按上游 third_party/mbedtls 的清单直接编源码，见 cmake/mbedtls.cmake。
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/mbedtls.cmake")

# 上游 GN 构建给第三方库加 -fPIC（cflags），协议核心是动态库，静态依赖同样要加。
set_property(TARGET iotc_libsec iotc_libcoap iotc_cjson iotc_mbedtls
    PROPERTY POSITION_INDEPENDENT_CODE ON)

find_package(Threads REQUIRED)

# ---------------------------------------------------------------------------
# 协议核心库：移植的上游源码 + 对外接口实现
# ---------------------------------------------------------------------------

add_library(oneconnect_core SHARED)

target_sources(oneconnect_core PRIVATE
    # 移植自上游 common（工具与常量）
    common/utils/common_util.cpp
    common/utils/countdown_timer.cpp
    common/utils/delayed_timer.cpp
    common/utils/interval_timer.cpp
    common/utils/iotc_json_object.cpp
    common/utils/time_util.cpp
    # 移植新增：日志输出端
    common/utils/iotc_log_output.cpp
    # 移植自上游 core/adapter/crypto（mbedtls 后端）
    core/adapter/crypto/mbedtls/iotc_aes.cpp
    core/adapter/crypto/mbedtls/iotc_base64.cpp
    core/adapter/crypto/mbedtls/iotc_drbg.cpp
    core/adapter/crypto/mbedtls/iotc_kdf.cpp
    core/adapter/crypto/mbedtls/iotc_md.cpp
    core/adapter/crypto/mbedtls/iotc_mpi.cpp
    core/adapter/crypto/mbedtls/iotc_x25519.cpp
    core/adapter/crypto/utils/aes_gcm_util.cpp
    core/adapter/crypto/utils/crypto_base64.cpp
    core/adapter/crypto/utils/crypto_kdf.cpp
    core/adapter/crypto/utils/crypto_random.cpp
    core/adapter/crypto/utils/crypto_sha256.cpp
    # 移植自上游 core/adapter/kv（posix 后端）+ 移植新增的根目录配置
    core/adapter/kv/iotc_kv.cpp
    core/adapter/kv/backend/iotc_kv_backend_posix.cpp
    core/adapter/kv/backend/iotc_kv_root.cpp
    # 移植新增：本机 IP 提供方（getifaddrs）
    core/adapter/net/src/iot_net_utils.cpp
    # 移植自上游 core/adapter/coap（IOTC_COAP_SUPPORT 部分）
    core/adapter/coap/coap_client.cpp
    core/adapter/coap/coap_server.cpp
    # 移植自上游 core/connect_adapter
    core/connect_adapter/src/iotc_device_add_adapter.cpp
    core/connect_adapter/src/iotc_device_control_adapter.cpp
    core/connect_adapter/src/iotc_device_add_cache.cpp
    # 移植自上游 core/device_add/api
    core/device_add/api/device_add_api.cpp
    core/device_add/api/device_add_impl.cpp
    # 移植自上游 core/device_add/wifi（仅 CoAP 扫描链路，softAP 部分不搬，
    # 见 docs/porting-notes.md）
    core/device_add/wifi/src/coap_device_scan_manager.cpp
    core/device_add/wifi/src/wifi_device_manager.cpp
    # 移植自上游 core/device_mgr（CoAP 部分）
    core/device_mgr/device_manager_impl.cpp
    core/device_mgr/coap/src/iotc_base_control_manager.cpp
    core/device_mgr/coap/src/iotc_coap_control_manager.cpp
    core/device_mgr/coap/src/session_structure.cpp
    # 移植自上游 core/home_base/coap
    core/home_base/coap/coap_device_api.cpp
    core/home_base/coap/build/base_builder.cpp
    core/home_base/coap/build/coap_device_info_builder.cpp
    core/home_base/coap/build/coap_oh_device_info_builder.cpp
    core/home_base/coap/build/coap_oh_local_control_device_info_builder.cpp
    core/home_base/coap/build/coap_query_device_builder.cpp
    core/home_base/coap/build/coap_register_builder.cpp
    core/home_base/coap/build/coap_session_interface_builder.cpp
    core/home_base/coap/build/coap_speke_builder.cpp
    core/home_base/coap/build/iot_coap_config_builder.cpp
    core/home_base/coap/build/iot_coap_control_builder.cpp
    core/home_base/coap/model/coap_session_entity.cpp
    core/home_base/coap/model/coap_session_interface_entity_model.cpp
    core/home_base/coap/model/coap_session_response_entity_model.cpp
    core/home_base/coap/model/iot_coap_session_entity.cpp
    core/home_base/coap/utils/local_coap_client.cpp
    core/home_base/coap/utils/local_coap_server.cpp
    # 移植自上游 core/home_base/db
    core/home_base/db/iot_device_info_manager.cpp
    core/home_base/db/iot_device_info_cache.cpp
    core/home_base/db/table/iot_deviceInfo_table.cpp
    core/home_base/db/strage/kv_storage.cpp
    core/home_base/db/strage/rdb_storage.cpp
    core/home_base/db/strage/iot_connect_db.cpp
    # 移植自上游 core/home_base/speke（不含 BLE 传输）
    core/home_base/speke/adapter/speke_negotiate_adapter.cpp
    core/home_base/speke/adapter/speke_negotiate_manager.cpp
    core/home_base/speke/entity/configured_version_info.cpp
    core/home_base/speke/entity/confirm_params.cpp
    core/home_base/speke/entity/identity_info.cpp
    core/home_base/speke/entity/message_config.cpp
    core/home_base/speke/entity/operation_parameter.cpp
    core/home_base/speke/entity/parameter_builder.cpp
    core/home_base/speke/entity/pass_through_data.cpp
    core/home_base/speke/entity/payload_response.cpp
    core/home_base/speke/entity/version_info.cpp
    core/home_base/speke/request/auth_key_agree_request.cpp
    core/home_base/speke/request/request_base.cpp
    core/home_base/speke/request/request_manager.cpp
    core/home_base/speke/request/request_status.cpp
    core/home_base/speke/request/speke_task.cpp
    core/home_base/speke/request/speke_task_status.cpp
    core/home_base/speke/request/status_base.cpp
    core/home_base/speke/request/task_base.cpp
    core/home_base/speke/request/task_timer.cpp
    core/home_base/speke/security/auth_callback_methods.cpp
    core/home_base/speke/security/e2e_security_api.cpp
    core/home_base/speke/security/hw_device_auth_manager.cpp
    core/home_base/speke/security/iot_security_manager.cpp
    core/home_base/speke/security/security_adapter.cpp
    core/home_base/speke/security/security_cipher.cpp
    core/home_base/speke/security/security_pin.cpp
    core/home_base/speke/security/security_session_manager.cpp
    core/home_base/speke/security/speke_utils.cpp
    core/home_base/speke/security/x25519/hash_to_curve_x25519.cpp
    core/home_base/speke/transfer/speke_entity.cpp
    core/home_base/speke/transfer/speke_request.cpp
    core/home_base/speke/transfer/speke_transfer_factory.cpp
    core/home_base/speke/transfer/coap/speke_request_over_coap.cpp
    core/home_base/speke/transfer/coap/speke_transfer_over_coap.cpp
    # 对外接口实现（进程内装配，取代上游 services 层）
    src/iotc_device_manager.cpp
    src/oneconnect_log.cpp
    src/oneconnect_config.cpp
    src/oneconnect_credential.cpp
    src/oneconnect_media_token.cpp
)

set(ONECONNECT_INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    common/constant
    common/entity
    common/utils/include
    core/adapter/coap
    core/adapter/crypto/mbedtls/include
    core/adapter/crypto/utils/include
    core/adapter/kv
    core/adapter/kv/backend
    core/adapter/net/include
    core/connect_adapter/include
    core/device_add/api/include
    core/device_add/wifi/include
    core/device_mgr
    core/device_mgr/coap/include
    core/home_base/coap
    core/home_base/coap/build
    core/home_base/coap/model
    core/home_base/coap/utils
    core/home_base/db
    core/home_base/db/strage
    core/home_base/db/table
    core/home_base/speke/adapter
    core/home_base/speke/callback
    core/home_base/speke/entity
    core/home_base/speke/request
    core/home_base/speke/security
    core/home_base/speke/security/x25519
    core/home_base/speke/transfer
    core/home_base/speke/transfer/coap
    core/home_base/speke/util
)
target_include_directories(oneconnect_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_include_directories(oneconnect_core PRIVATE ${ONECONNECT_INCLUDE_DIRS})

# 与上游 GN 的特性宏一致：只开 CoAP（IOTC_COAP_SUPPORT），不开 Wi-Fi/蓝牙
# （wifi_lite 与 BLE 适配层不在移植范围，见 docs/porting-notes.md）。
# IOTC_LOG_LEVEL 不定义，走 iotc_log.h 里的默认值 0：全部级别编入，运行期由
# 对外日志开关裁剪。
target_compile_definitions(oneconnect_core PRIVATE IOTC_COAP_SUPPORT)

target_compile_options(oneconnect_core PRIVATE -Wall)

target_link_libraries(oneconnect_core PUBLIC
    iotc_libcoap
    iotc_cjson
    iotc_mbedtls
    Threads::Threads
)

# ---------------------------------------------------------------------------
# 测试：只通过对外接口测（见规格的测试决定）
# ---------------------------------------------------------------------------
if(ONECONNECT_BUILD_TESTS)
    enable_testing()
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    add_subdirectory("${THIRD_PARTY_DIR}/googletest" "${CMAKE_BINARY_DIR}/googletest-build" EXCLUDE_FROM_ALL)

    add_executable(oneconnect_core_tests
        tests/public/device_manager_test.cpp
        tests/public/log_switch_test.cpp
        tests/public/config_test.cpp
        tests/public/credential_test.cpp
        tests/public/pairing_test.cpp
        tests/public/scan_cache_test.cpp
        tests/public/media_token_test.cpp
    )
    target_include_directories(oneconnect_core_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    # 测试的「布置/断言」需要（pairing/scan_cache：把设备放进发现缓存等价
    # 一次真实扫描；缓存拓扑测试进一步直接布置条目以强制 ①/②
    # 应答的到达顺序，并直读连接路径读的那份缓存做断言——偏离已在
    # scan_cache_test.cpp 文件头与 porting-notes.md 第 12 节记档）。
    target_include_directories(oneconnect_core_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/core/connect_adapter/include)
    target_link_libraries(oneconnect_core_tests PRIVATE oneconnect_core gtest_main)
    add_test(NAME oneconnect_public_interface COMMAND oneconnect_core_tests)

    # 设备发现 e2e：对端是真实的虚拟摄像头进程，需要真实网络与
    # 真实时长，单独成目标并打 e2e 标签——快速回路（bash build.sh）排除，
    # 全量（bash build.sh --e2e）包含。虚拟摄像头二进制的默认位置与
    # device/linux/virtual_camera/tools/check_discovery.sh 的构建目录约定一致（组件根目录下的
    # build/virtual_camera）；环境变量 ONECONNECT_VC_BIN 可覆盖，以后换
    # 真实摄像头对端时同走这个口子。
    add_executable(oneconnect_discovery_e2e_tests
        tests/public/discovery_e2e_test.cpp
    )
    target_include_directories(oneconnect_discovery_e2e_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_libraries(oneconnect_discovery_e2e_tests PRIVATE oneconnect_core gtest_main)
    target_compile_definitions(oneconnect_discovery_e2e_tests PRIVATE
        ONECONNECT_VC_BIN_DEFAULT="${VC_BUILD_DIR}/virtual_camera")
    add_test(NAME oneconnect_discovery_e2e COMMAND oneconnect_discovery_e2e_tests)
    set_tests_properties(oneconnect_discovery_e2e PROPERTIES LABELS e2e)

    # 取本机地址的网卡选择 e2e：网络命名空间里两张 veth、默认路由
    # 走其一，断言 GetLocalIp 选默认路由一侧；无默认路由回退优先级；单卡照常。
    # 直测移植适配层的内部函数（对「经公共接口测」的记录在案的偏离，见用例
    # 文件头），经公共接口的等价验证由发现 e2e 承担。需要 root 创建命名空间，
    # 非 root 自动跳过，验收时以 root 跑。链 gtest 而非 gtest_main：用例的
    # 二进制自带 main——探测模式（--print-local-ip）要在命名空间里被
    # ip netns exec 调起，走不了 gtest_main 的入口。
    add_executable(oneconnect_net_utils_e2e_tests
        tests/public/net_utils_e2e_test.cpp
    )
    target_include_directories(oneconnect_net_utils_e2e_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/core/adapter/net/include)
    target_link_libraries(oneconnect_net_utils_e2e_tests PRIVATE oneconnect_core gtest)
    add_test(NAME oneconnect_net_utils_e2e COMMAND oneconnect_net_utils_e2e_tests)
    set_tests_properties(oneconnect_net_utils_e2e PROPERTIES LABELS e2e)

    # 控制端 CLI：独立进程扮演另一台控制中枢控制端/控制中枢重启后的新进程
    # （--kv-root 决定控制端身份），配对 e2e 用它；也是 06 上板前手动联调的雏形。
    # 见 tests/public/controller_cli.cpp 文件头的用法说明。
    add_executable(controller_cli
        tests/public/controller_cli.cpp
    )
    target_include_directories(controller_cli PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_libraries(controller_cli PRIVATE oneconnect_core)

    # 配对 e2e：对端是真实的虚拟摄像头进程（含 0040/0090/0100/0110
    # 四枚无云部署补丁），「另一台控制端 / 控制中枢重启」经 controller_cli 独立进程扮演。
    # 与发现 e2e 同标签：快速回路排除，bash build.sh --e2e 全量包含。
    # 场景五等设备侧 SPEKE peer 过期再发起（约 100 秒），套件因此较长。
    add_executable(oneconnect_pairing_e2e_tests
        tests/public/pairing_e2e_test.cpp
    )
    target_include_directories(oneconnect_pairing_e2e_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_libraries(oneconnect_pairing_e2e_tests PRIVATE oneconnect_core gtest_main)
    target_compile_definitions(oneconnect_pairing_e2e_tests PRIVATE
        ONECONNECT_VC_BIN_DEFAULT="${VC_BUILD_DIR}/virtual_camera"
        ONECONNECT_CONTROLLER_CLI_DEFAULT="${CMAKE_BINARY_DIR}/controller_cli")
    add_test(NAME oneconnect_pairing_e2e COMMAND oneconnect_pairing_e2e_tests)
    set_tests_properties(oneconnect_pairing_e2e PROPERTIES LABELS e2e)

    # 事件上报 e2e：复用配对基座，订阅事件后经虚拟摄像头的 stdin
    # 行协议触发上报；线形状契约断言 docs/contracts/person-passed-event.md。
    # 与配对 e2e 同标签：快速回路排除，bash build.sh --e2e 全量包含。
    add_executable(oneconnect_event_e2e_tests
        tests/public/event_e2e_test.cpp
    )
    target_include_directories(oneconnect_event_e2e_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_libraries(oneconnect_event_e2e_tests PRIVATE oneconnect_core gtest_main)
    target_compile_definitions(oneconnect_event_e2e_tests PRIVATE
        ONECONNECT_VC_BIN_DEFAULT="${VC_BUILD_DIR}/virtual_camera"
        ONECONNECT_CONTROLLER_CLI_DEFAULT="${CMAKE_BINARY_DIR}/controller_cli")
    add_test(NAME oneconnect_event_e2e COMMAND oneconnect_event_e2e_tests)
    set_tests_properties(oneconnect_event_e2e PROPERTIES LABELS e2e)

    # 解除配对 e2e（设备侧半边）：契约断言 docs/contracts/
    # unpair-command.md；指令经 customSecData 通道的字符状态数组下发，
    # 设备恢复（IotcOhRestore + 补丁 0120/0130）后以进程退出模拟重启。
    # 与配对 e2e 同标签：快速回路排除，bash build.sh --e2e 全量包含。
    add_executable(oneconnect_unpair_e2e_tests
        tests/public/unpair_e2e_test.cpp
    )
    target_include_directories(oneconnect_unpair_e2e_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_libraries(oneconnect_unpair_e2e_tests PRIVATE oneconnect_core gtest_main)
    target_compile_definitions(oneconnect_unpair_e2e_tests PRIVATE
        ONECONNECT_VC_BIN_DEFAULT="${VC_BUILD_DIR}/virtual_camera"
        ONECONNECT_CONTROLLER_CLI_DEFAULT="${CMAKE_BINARY_DIR}/controller_cli")
    add_test(NAME oneconnect_unpair_e2e COMMAND oneconnect_unpair_e2e_tests)
    set_tests_properties(oneconnect_unpair_e2e PROPERTIES LABELS e2e)

    # 日志开关演示（用日志关、开各跑一遍展示差异）：
    #   ./oneconnect_log_demo <临时目录>
    add_executable(oneconnect_log_demo examples/log_switch_demo.cpp)
    target_link_libraries(oneconnect_log_demo PRIVATE oneconnect_core)
endif()
