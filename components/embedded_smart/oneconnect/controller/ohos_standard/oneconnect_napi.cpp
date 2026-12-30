/*
 * liboneconnect_napi.so —— ArkTS 与设备管理之间的桥。
 *
 * 本文件只做线程切换（napi_threadsafe_function）、参数编组和启动、停止，不含业务逻辑：
 * 配对、连接、探活、移除的次序与状态都在设备管理里（oneconnect/controller/management/，同一份源码的电脑版
 * 测试见 oneconnect/tests/pc/），这里不重复实现。桥在界面上是否接对，按清单上板验证。
 *
 * ArkTS 侧接口（命名参考官方 DeviceManager.ets，见 core/docs/api.md「应用接入形态」；
 * 日志开关与初始化沿用官方的名字，扫描、配对、移除、释放按本应用的需要命名）：
 *   setEventCallback(callback: (event: string) => void): number   0 成功；须先于 init
 *   init(kvRootDir: string): number          0 成功，其余为协议核心的错误码
 *   setProtocolLogEnabled(enabled: boolean): void
 *   setProtocolLogLevel(level: number): void 0=DEBUG…5=OFF
 *   startScan(): void                        重新扫描
 *   pairDevice(udid: string): void           用固定开发 PIN 配对
 *   removeDevice(udid: string): void         移除（解除配对）
 *   getSnapshot(): string                    当前状态快照 JSON（形状见 device/controller/device_controller.h）
 *   release(): void                          停止并释放
 *
 * 事件以 JSON 字符串经 callback 送回（在 ArkTS 线程上执行），类型见 device_controller.h 文件头。
 * 设备管理送出的每一种事件都原样转给界面，由界面决定处理哪几种。
 * 界面的做法是「收到 changed 就重新取快照」，所以 changed 事件排队满了被丢弃也无妨；
 * 配对失败、移除完成这类事件各自单独送出，队列给得足够大。
 *
 * 协议核心在进程里只有一份：init 启动设备管理（协议核心随它初始化），release 停止。
 * 两者成对使用；init 时如果上一次的还没有停，先停掉上一次的。
 */

#include <napi/native_api.h>

#include <chrono>
#include <memory>
#include <mutex>
#include <string>

#include "hilog/log.h"

#include "device_controller.h"
#include "oneconnect_log.h"

namespace {

/* hilog/log.h 自带 LOG_DOMAIN/LOG_TAG 宏定义，常量须避开这两个名字。 */
constexpr unsigned int APP_LOG_DOMAIN = 0x0C06; /* OneConnect 的 hilog 域 */
constexpr char APP_LOG_TAG[] = "OneConnectApp";

/* 第一版使用与官方样例一致的开发固定 PIN；产品化的 PIN 展示方式以后再做。 */
constexpr char kDevPin[] = "01234567";
constexpr char kStoreFileName[] = "/paired-devices.json";
constexpr size_t kEventQueueSize = 256;

using OHOS::IotcManagement::LogLevel;
using OHOS::IotcManagement::SetProtocolLogEnabled;
using OHOS::IotcManagement::SetProtocolLogLevel;
using OHOS::IotcManagement::SetProtocolLogOutput;
using OneConnectApp::DeviceController;

/* 桥的全部可变状态：一份设备管理，和一个把事件送到 ArkTS 线程的线程安全函数。 */
struct BridgeState {
    std::mutex mutex; /* 保护 controller 与 tsfn */
    std::unique_ptr<DeviceController> controller;
    napi_threadsafe_function tsfn = nullptr;
};

BridgeState g_state;

/* 协议日志 → hilog（联调定位用）。输出端在协议核心的日志线程里被调用，
 * OH_LOG_Print 自身线程安全。 */
void HilogOutput(LogLevel level, const std::string& message)
{
    /* 核心的 LogLevel 0..5（OFF 实际不会输出），hilog 只到 FATAL(4)。 */
    static const ::LogLevel kHilogLevel[] = { LOG_DEBUG, LOG_INFO, LOG_WARN,
        LOG_ERROR, LOG_FATAL, LOG_FATAL };
    if (level < LogLevel::DEBUG || level > LogLevel::OFF) {
        return;
    }
    OH_LOG_Print(LOG_APP, kHilogLevel[static_cast<int32_t>(level)], APP_LOG_DOMAIN,
        APP_LOG_TAG, "%{public}s", message.c_str());
}

/* 设备管理的事件 → ArkTS 线程。在协议核心的回调线程或设备管理的定时线程上被调用。 */
void PostEvent(const std::string& json)
{
    auto* payload = new std::string(json);
    std::lock_guard<std::mutex> lock(g_state.mutex);
    if (g_state.tsfn == nullptr) {
        delete payload;
        return;
    }
    if (napi_call_threadsafe_function(g_state.tsfn, payload, napi_tsfn_nonblocking) != napi_ok) {
        OH_LOG_Print(LOG_APP, LOG_ERROR, APP_LOG_DOMAIN, APP_LOG_TAG, "event dropped: %{public}s", payload->c_str());
        delete payload;
    }
}

void CallJsEvent(napi_env env, napi_value jsCallback, void* /*context*/, void* data)
{
    std::unique_ptr<std::string> payload(static_cast<std::string*>(data));
    napi_value json;
    napi_value undefined;
    napi_create_string_utf8(env, payload->c_str(), payload->size(), &json);
    napi_get_undefined(env, &undefined);
    napi_call_function(env, undefined, jsCallback, 1, &json, nullptr);
}

napi_value MakeInt32(napi_env env, int32_t value)
{
    napi_value result;
    napi_create_int32(env, value, &result);
    return result;
}

napi_value MakeUndefined(napi_env env)
{
    napi_value undefined;
    napi_get_undefined(env, &undefined);
    return undefined;
}

bool GetStringArg(napi_env env, napi_value value, std::string& out)
{
    size_t length = 0;
    if (napi_get_value_string_utf8(env, value, nullptr, 0, &length) != napi_ok) {
        return false;
    }
    out.resize(length + 1);
    size_t written = 0;
    if (napi_get_value_string_utf8(env, value, &out[0], out.size(), &written) != napi_ok) {
        return false;
    }
    out.resize(written);
    return true;
}

napi_value SetEventCallback(napi_env env, napi_callback_info info)
{
    size_t argc = 1;
    napi_value args[1] = { nullptr };
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    if (argc < 1) {
        napi_throw_type_error(env, nullptr, "setEventCallback(callback) 缺回调参数");
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(g_state.mutex);
    if (g_state.tsfn != nullptr) {
        /* 释放旧的：graceful 让已入队的事件仍会送完，之后不再被调用。 */
        napi_release_threadsafe_function(g_state.tsfn, napi_tsfn_release);
        g_state.tsfn = nullptr;
    }
    napi_value resourceName;
    napi_create_string_utf8(env, "oneconnect_events", NAPI_AUTO_LENGTH, &resourceName);
    /* 队列满时丢弃（nonblocking）：见文件头。 */
    if (napi_create_threadsafe_function(env, args[0], nullptr, resourceName, kEventQueueSize, 1,
        nullptr, nullptr, nullptr, CallJsEvent, &g_state.tsfn) != napi_ok) {
        g_state.tsfn = nullptr;
        return MakeInt32(env, -1);
    }
    return MakeInt32(env, 0);
}

napi_value Init(napi_env env, napi_callback_info info)
{
    size_t argc = 1;
    napi_value args[1] = { nullptr };
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    if (argc < 1) {
        napi_throw_type_error(env, nullptr, "init(kvRootDir: string) 需要键值根目录参数");
        return nullptr;
    }
    std::string kvRoot;
    if (!GetStringArg(env, args[0], kvRoot) || kvRoot.empty()) {
        napi_throw_type_error(env, nullptr, "kvRootDir 必须是非空字符串");
        return nullptr;
    }

    /* 协议日志进 hilog，联调时用 hilog 过滤域 0x0C06。键值根目录必须在初始化协议核心
     * 之前配置（见 core/docs/api.md「初始化与配置」），这件事在 DeviceController::Start 里做。 */
    SetProtocolLogOutput(HilogOutput);

    /* init 与 release 成对；万一没有 release 就又 init，先停掉上一个——协议核心在
     * 进程里只有一份，两份设备管理同时用它会让状态互相覆盖。停止要在桥的锁外做。 */
    std::unique_ptr<DeviceController> previous;
    {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        previous = std::move(g_state.controller);
    }
    if (previous != nullptr) {
        previous->Stop();
    }

    auto controller = std::make_unique<DeviceController>();
    OneConnectApp::ControllerOptions options;
    options.kvRootDir = kvRoot;
    options.storePath = kvRoot + kStoreFileName;
    options.pinCode = kDevPin;
    const int32_t rc = controller->Start(options, [](const std::string& event) { PostEvent(event); });
    if (rc != 0) {
        OH_LOG_Print(LOG_APP, LOG_ERROR, APP_LOG_DOMAIN, APP_LOG_TAG, "init rc=%{public}d", rc);
        return MakeInt32(env, rc);
    }

    std::lock_guard<std::mutex> lock(g_state.mutex);
    g_state.controller = std::move(controller);
    return MakeInt32(env, 0);
}

napi_value SetProtocolLogEnabled(napi_env env, napi_callback_info info)
{
    size_t argc = 1;
    napi_value args[1] = { nullptr };
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    bool enabled = false;
    if (argc >= 1 && napi_get_value_bool(env, args[0], &enabled) == napi_ok) {
        SetProtocolLogEnabled(enabled);
    }
    return MakeUndefined(env);
}

napi_value SetProtocolLogLevel(napi_env env, napi_callback_info info)
{
    size_t argc = 1;
    napi_value args[1] = { nullptr };
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    int32_t level = -1;
    if (argc >= 1 && napi_get_value_int32(env, args[0], &level) == napi_ok && level >= 0 && level <= 5) {
        SetProtocolLogLevel(static_cast<LogLevel>(level));
    }
    return MakeUndefined(env);
}

napi_value StartScan(napi_env env, napi_callback_info info)
{
    (void)info;
    DeviceController* controller = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        controller = g_state.controller.get();
    }
    if (controller != nullptr) {
        controller->StartScan();
    }
    return MakeUndefined(env);
}

/* 取出唯一的字符串参数，并在锁外调用设备管理的对应方法（它内部另有锁，回调也会回来加锁）。 */
template <typename Action>
napi_value WithDevice(napi_env env, napi_callback_info info, const char* name, Action action)
{
    size_t argc = 1;
    napi_value args[1] = { nullptr };
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    std::string udid;
    if (argc < 1 || !GetStringArg(env, args[0], udid) || udid.empty()) {
        napi_throw_type_error(env, nullptr, name);
        return nullptr;
    }
    DeviceController* controller = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        controller = g_state.controller.get();
    }
    if (controller != nullptr) {
        action(controller, udid);
    }
    return MakeUndefined(env);
}

napi_value PairDevice(napi_env env, napi_callback_info info)
{
    return WithDevice(env, info, "pairDevice(udid: string) 需要设备标识参数", [](DeviceController* controller,
        const std::string& udid) { controller->Pair(udid); });
}

napi_value RemoveDevice(napi_env env, napi_callback_info info)
{
    return WithDevice(env, info, "removeDevice(udid: string) 需要设备标识参数", [](DeviceController* controller,
        const std::string& udid) { controller->Remove(udid); });
}

napi_value GetSnapshot(napi_env env, napi_callback_info info)
{
    (void)info;
    std::string json;
    {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        if (g_state.controller != nullptr) {
            json = g_state.controller->SnapshotJson();
        }
    }
    napi_value result;
    napi_create_string_utf8(env, json.c_str(), json.size(), &result);
    return result;
}

napi_value Release(napi_env env, napi_callback_info info)
{
    (void)info;
    const auto startedAt = std::chrono::steady_clock::now();
    /* 先停止（结束定时线程、断开会话、释放协议核心），再收掉事件通道。停止可能要等
     * 设备管理的线程退出，而那个线程或许正等着这把锁来送事件——所以停止必须在锁外做。
     * 这个方法在界面线程上被调用，而系统会结束界面线程连续阻塞超过 6 秒的应用，
     * 所以把停止用了多久写进日志。 */
    std::unique_ptr<DeviceController> controller;
    {
        std::lock_guard<std::mutex> lock(g_state.mutex);
        controller = std::move(g_state.controller);
    }
    if (controller != nullptr) {
        controller->Stop();
        controller.reset();
        OH_LOG_Print(LOG_APP, LOG_INFO, APP_LOG_DOMAIN, APP_LOG_TAG,
            "release: device management stopped in %{public}lld ms",
            static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - startedAt).count()));
    }
    std::lock_guard<std::mutex> lock(g_state.mutex);
    if (g_state.tsfn != nullptr) {
        napi_release_threadsafe_function(g_state.tsfn, napi_tsfn_release);
        g_state.tsfn = nullptr;
    }
    return MakeUndefined(env);
}

napi_value InitModule(napi_env env, napi_value exports)
{
    static napi_property_descriptor desc[] = {
        { "setEventCallback", nullptr, SetEventCallback, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "init", nullptr, Init, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "setProtocolLogEnabled", nullptr, SetProtocolLogEnabled, nullptr, nullptr,
            nullptr, napi_default, nullptr },
        { "setProtocolLogLevel", nullptr, SetProtocolLogLevel, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "startScan", nullptr, StartScan, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "pairDevice", nullptr, PairDevice, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "removeDevice", nullptr, RemoveDevice, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "getSnapshot", nullptr, GetSnapshot, nullptr, nullptr, nullptr, napi_default, nullptr },
        { "release", nullptr, Release, nullptr, nullptr, nullptr, napi_default, nullptr },
    };
    napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc);
    return exports;
}

/* nm_modname 与产物名对应：liboneconnect_napi.so → 'oneconnect_napi'，
 * ArkTS 侧 import oneconnect from 'liboneconnect_napi.so'。 */
napi_module g_module = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = InitModule,
    .nm_modname = "oneconnect_napi",
    .nm_priv = nullptr,
    .reserved = { 0 },
};

} // namespace

extern "C" __attribute__((constructor)) void RegisterOneConnectNapi(void)
{
    napi_module_register(&g_module);
}
