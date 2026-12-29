/*
 * Copyright (c) 2026 OneConnect Project Contributors
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/*
 * DeviceManager / ConnectSession 的进程内实现（移植层，见 docs/porting-notes.md）：
 * 上游的 inner_kits 实现经 services 层（samgr_lite + ipc_lite，仅小型系统存在）
 * 调用协议核心；本文件把同一套调用直接落到 core/connect_adapter 上。
 * 序列化、事件码→事件名的映射、扫描参数都与上游 services 层保持一致：
 * - services/client/iotc_management_service_client.cpp（请求的 JSON 序列化）
 * - services/service/iotc_management_server.cpp（扫描实体参数：次数 5、间隔 2000ms）
 * - services/service/iotc_management_callback_proxy.cpp + services/client/
 *   iotc_subscribe_callback_stub.cpp（订阅结果的解包：1006450→数据上报，
 *   1006451→连接状态，事件名见 iotc_constants.h）
 */

#include "iotc_device_manager.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "iotc_constants.h"
#include "iotc_device_add_adapter.h"
#include "iotc_device_add_cache.h"
#include "iotc_device_control_adapter.h"
#include "iotc_coap_control_manager.h"
#include "iotc_json_object.h"
#include "iotc_kv_backend.h"
#include "iotc_kv_root.h"
#include "iotc_log.h"
#include "iotc_management.h"
#include "iot_net_utils.h"
#include "oneconnect_credential.h"

namespace OHOS {
namespace IotcManagement {
namespace {

/* 与上游客户端（IotManagementServiceClient）的 isInit_ 对应的进程内初始化状态。 */
std::mutex g_initMutex;
bool g_initialized = false;

int32_t MapKvPrepareResult(int32_t backendResult)
{
    switch (backendResult) {
        case IOTC_KV_BACKEND_OK:
            return CommonConstants::COMMON_SUCCESS;
        case IOTC_KV_BACKEND_INVALID_ARGUMENT:
            return CommonConstants::COMMON_PARAMETER_INVALID;
        default:
            return CommonConstants::IOTC_ADAPTER_KV_ERR_INIT;
    }
}

/* 与上游 services/client/iotc_management_service_client.cpp 的序列化一致。 */
std::string SerializeConnectRequest(const ConnectRequest& request)
{
    IotcJsonObject* jsonObj = IotcJsonObject::CreateObject();
    if (jsonObj == nullptr || jsonObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("SerializeConnectRequest create json failed");
        if (jsonObj != nullptr) {
            delete jsonObj;
        }
        return "";
    }

    jsonObj->AddString2Obj(CommonConstants::UDID, request.udid);
    jsonObj->AddString2Obj(CommonConstants::PIN_CODE, request.pinCode);
    jsonObj->AddNumber2Obj(CommonConstants::CONNECT_TYPE, static_cast<uint32_t>(request.connectType));
    const AuthInfo& authInfo = request.authInfo;
    if (!authInfo.authCodeId.empty() || !authInfo.authCode.empty() || !authInfo.uidHash.empty() ||
        !authInfo.devId.empty()) {
        IotcJsonObject* authInfoObj = IotcJsonObject::CreateObject();
        if (authInfoObj == nullptr || authInfoObj->GetJsonObject() == nullptr) {
            IOTC_LOGE("SerializeConnectRequest create authInfo json failed");
            if (authInfoObj != nullptr) {
                delete authInfoObj;
            }
            jsonObj->DeleteJson();
            delete jsonObj;
            return "";
        }
        authInfoObj->AddString2Obj(CommonConstants::AUTH_CODE_ID, authInfo.authCodeId);
        authInfoObj->AddString2Obj(CommonConstants::AUTH_CODE, authInfo.authCode);
        authInfoObj->AddString2Obj(CommonConstants::UID_HASH, authInfo.uidHash);
        authInfoObj->AddString2Obj(CommonConstants::DEV_ID, authInfo.devId);
        jsonObj->AddItem2Obj(CommonConstants::AUTH_INFO, *authInfoObj);
        delete authInfoObj;
    }
    IotcJsonObject* connectParamObj = IotcJsonObject::CreateObject();
    if (connectParamObj == nullptr || connectParamObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("SerializeConnectRequest create connectParam json failed");
        if (connectParamObj != nullptr) {
            delete connectParamObj;
        }
        jsonObj->DeleteJson();
        delete jsonObj;
        return "";
    }
    connectParamObj->AddBool2Obj(CommonConstants::IS_NEED_BOUND, request.connectParam.isNeedBound);
    connectParamObj->AddBool2Obj(CommonConstants::IS_NEED_UNBIND, request.connectParam.isNeedUnbind);
    jsonObj->AddItem2Obj(CommonConstants::CONNECT_PARAM, *connectParamObj);
    delete connectParamObj;

    std::string jsonStr = jsonObj->Print2String();
    jsonObj->DeleteJson();
    delete jsonObj;
    return jsonStr;
}

/* 与上游 services/client 的 SendCommand 序列化一致。 */
std::string SerializeSendCommand(const std::string& udid, uint32_t connectType,
    const std::string& serviceName, const std::string& body)
{
    IotcJsonObject* jsonObj = IotcJsonObject::CreateObject();
    if (jsonObj == nullptr || jsonObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("SerializeSendCommand create json failed");
        if (jsonObj != nullptr) {
            delete jsonObj;
        }
        return "";
    }
    jsonObj->AddString2Obj(CommonConstants::UDID, udid);
    jsonObj->AddNumber2Obj(CommonConstants::CONNECT_TYPE, connectType);
    jsonObj->AddString2Obj(CommonConstants::SERVICE_NAME, serviceName);
    jsonObj->AddString2Obj(CommonConstants::BODY, body);
    std::string jsonStr = jsonObj->Print2String();
    jsonObj->DeleteJson();
    delete jsonObj;
    return jsonStr;
}

/* 与上游 services/client/iotc_management_service_client.cpp 的 StartConfigureNetwork
 * 序列化一致（键与取值照抄：Wi-Fi 字段在 CoAP 配对时为空串，适配层收到
 * SCAN_COAP 也会清空它们）。 */
std::string SerializeConfigureNetworkRequest(const ConfigureNetworkRequest& request)
{
    IotcJsonObject* jsonObj = IotcJsonObject::CreateObject();
    if (jsonObj == nullptr || jsonObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("SerializeConfigureNetworkRequest create json failed");
        if (jsonObj != nullptr) {
            delete jsonObj;
        }
        return "";
    }
    jsonObj->AddString2Obj(CommonConstants::UDID, request.udid);
    jsonObj->AddString2Obj(CommonConstants::PIN_CODE, request.pinCode);
    jsonObj->AddString2Obj(CommonConstants::WIFI_SSID, request.wifiSsid);
    jsonObj->AddString2Obj(CommonConstants::WIFI_PWD, request.wifiPwd);
    jsonObj->AddNumber2Obj(CommonConstants::CONNECT_TYPE, static_cast<uint32_t>(request.connectType));
    IotcJsonObject* authInfoObj = IotcJsonObject::CreateObject();
    if (authInfoObj == nullptr || authInfoObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("SerializeConfigureNetworkRequest create authInfo json failed");
        if (authInfoObj != nullptr) {
            delete authInfoObj;
        }
        jsonObj->DeleteJson();
        delete jsonObj;
        return "";
    }
    authInfoObj->AddString2Obj(CommonConstants::AUTH_CODE_ID, request.authInfo.authCodeId);
    authInfoObj->AddString2Obj(CommonConstants::AUTH_CODE, request.authInfo.authCode);
    authInfoObj->AddString2Obj(CommonConstants::UID_HASH, request.authInfo.uidHash);
    authInfoObj->AddString2Obj(CommonConstants::DEV_ID, request.authInfo.devId);
    jsonObj->AddItem2Obj(CommonConstants::AUTH_INFO, *authInfoObj);
    delete authInfoObj;

    std::string jsonStr = jsonObj->Print2String();
    jsonObj->DeleteJson();
    delete jsonObj;
    return jsonStr;
}

/*
 * 从观察者表退订单个观察者：删除「已过期（weak_ptr 失效）或等于指定观察者」
 * 的表项。UnsubscribeEvent 与 UnsubscribeConnectState 原本各有一份一模一样
 * 的循环，提炼共用；调用方自行持锁。
 */
template <typename Observer>
void EraseObservers(std::vector<std::weak_ptr<Observer>>& observers,
    const std::shared_ptr<Observer>& observer)
{
    auto it = observers.begin();
    while (it != observers.end()) {
        auto locked = it->lock();
        if (!locked || locked == observer) {
            it = observers.erase(it);
        } else {
            ++it;
        }
    }
}

} // namespace

// ---------------------------------------------------------------------------
// ConnectSession
// ---------------------------------------------------------------------------

std::string ConnectSession::GetUdid() const
{
    return udid;
}

ScanProtocol ConnectSession::GetScannedProtocol() const
{
    return scannedProtocol;
}

int32_t ConnectSession::SubscribeEvent(std::shared_ptr<EventObserver> observer)
{
    if (!observer) {
        IOTC_LOGE("ConnectSession::SubscribeEvent observer is null");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    if (udid.empty()) {
        IOTC_LOGE("ConnectSession::SubscribeEvent udid is empty");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    /*
     * 上游经 IPC 传输时把事件包成 {"name":..., "data":...}；进程内直接按
     * 上游客户端解包后的语义映射：1006450 → 数据上报事件。
     */
    auto reportedError = std::make_shared<int32_t>(CommonConstants::COMMON_SUCCESS);
    auto impl = std::make_shared<BaseCallbackImpl>();
    impl->onResultFunc = [observer, udid = udid,
        reportedError](int32_t code, const std::string& data, const std::string& msg) {
        if (code == IOT_COAP_CONSTANTS::AP_EVENT_ON_CHARACTERISTIC_DATA_CHANGE) {
            observer->OnEvent(udid, CommonConstants::EVENT_NAME_ON_DEVICE_DATA_CHANGED, data);
            return;
        }
        if (code == CommonConstants::COMMON_SUCCESS) {
            return;
        }
        *reportedError = code;
        IOTC_LOGE("SubscribeEvent failed code=%{public}d msg=%{public}s", code, msg.c_str());
    };
    int32_t ret = IotDeviceControlAdapter::GetInstance().Subscribe(udid,
        static_cast<uint32_t>(scannedProtocol), CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT, impl);
    if (ret == CommonConstants::COMMON_SUCCESS) {
        ret = *reportedError;
    }
    if (ret != CommonConstants::COMMON_SUCCESS) {
        return ret;
    }
    {
        std::lock_guard<std::mutex> lock(observerMutex_);
        eventObservers_.push_back(observer);
    }
    return CommonConstants::COMMON_SUCCESS;
}

int32_t ConnectSession::UnsubscribeEvent(std::shared_ptr<EventObserver> observer)
{
    if (observer) {
        std::lock_guard<std::mutex> lock(observerMutex_);
        EraseObservers(eventObservers_, observer);
        if (!eventObservers_.empty()) {
            return CommonConstants::COMMON_SUCCESS;
        }
    } else {
        std::lock_guard<std::mutex> lock(observerMutex_);
        eventObservers_.clear();
    }
    return IotDeviceControlAdapter::GetInstance().Unsubscribe(udid,
        static_cast<uint32_t>(scannedProtocol), CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT);
}

int32_t ConnectSession::SubscribeConnectState(std::shared_ptr<ConnectStateObserver> observer)
{
    if (!observer) {
        IOTC_LOGE("ConnectSession::SubscribeConnectState observer is null");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    if (udid.empty()) {
        IOTC_LOGE("ConnectSession::SubscribeConnectState udid is empty");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    /* 1006451 → 连接状态事件，负载为 {"newStatus":N}，与上游客户端解包一致。 */
    auto reportedError = std::make_shared<int32_t>(CommonConstants::COMMON_SUCCESS);
    auto impl = std::make_shared<BaseCallbackImpl>();
    impl->onResultFunc = [observer, reportedError](int32_t code, const std::string& data,
        const std::string& msg) {
        if (code == IOT_COAP_CONSTANTS::AP_EVENT_ON_CONNECT_CHANGE) {
            int32_t newStatus = 0;
            IotcJsonObject* dataObj = IotcJsonObject::Parse(data);
            if (dataObj != nullptr && dataObj->GetJsonObject() != nullptr) {
                newStatus = dataObj->GetNumber(CommonConstants::NEW_STATUS, 0);
                dataObj->DeleteJson();
                delete dataObj;
            }
            observer->OnConnectStateChanged(static_cast<ConnectState>(newStatus));
            return;
        }
        if (code == CommonConstants::COMMON_SUCCESS) {
            return;
        }
        *reportedError = code;
        IOTC_LOGE("SubscribeConnectState failed code=%{public}d msg=%{public}s", code, msg.c_str());
    };
    int32_t ret = IotDeviceControlAdapter::GetInstance().Subscribe(udid,
        static_cast<uint32_t>(scannedProtocol), CommonConstants::SUBSCRIBE_TYPE_STATE_REPORT, impl);
    if (ret == CommonConstants::COMMON_SUCCESS) {
        ret = *reportedError;
    }
    if (ret != CommonConstants::COMMON_SUCCESS) {
        return ret;
    }
    {
        std::lock_guard<std::mutex> lock(observerMutex_);
        connectStateObservers_.push_back(observer);
    }
    return CommonConstants::COMMON_SUCCESS;
}

int32_t ConnectSession::UnsubscribeConnectState(std::shared_ptr<ConnectStateObserver> observer)
{
    if (observer) {
        std::lock_guard<std::mutex> lock(observerMutex_);
        EraseObservers(connectStateObservers_, observer);
        if (!connectStateObservers_.empty()) {
            return CommonConstants::COMMON_SUCCESS;
        }
    } else {
        std::lock_guard<std::mutex> lock(observerMutex_);
        connectStateObservers_.clear();
    }
    return IotDeviceControlAdapter::GetInstance().Unsubscribe(udid,
        static_cast<uint32_t>(scannedProtocol), CommonConstants::SUBSCRIBE_TYPE_STATE_REPORT);
}

int32_t ConnectSession::SendCommand(const std::string& serviceName, const std::string& body)
{
    if (udid.empty()) {
        IOTC_LOGE("ConnectSession::SendCommand udid is empty");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    std::string jsonStr = SerializeSendCommand(udid, static_cast<uint32_t>(scannedProtocol),
        serviceName, body);
    if (jsonStr.empty()) {
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    /* 与上游服务端一致：指令结果只记录日志，返回值仅表示提交结果。 */
    auto callback = std::make_shared<BaseCallbackImpl>();
    callback->onResultFunc = [](int32_t code, const std::string& data, const std::string& msg) {
        IOTC_LOGI("ConnectSession::SendCommand ret=%{public}d message=%{public}s data=%{public}s",
            code, msg.c_str(), data.c_str());
    };
    return IotDeviceControlAdapter::GetInstance().StartSendCommand(jsonStr, callback);
}

int32_t ConnectSession::Release()
{
    if (udid.empty()) {
        IOTC_LOGE("ConnectSession::Release udid is empty");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    int32_t ret = IotDeviceControlAdapter::GetInstance().DisconnectDevice(udid,
        static_cast<uint32_t>(scannedProtocol));
    if (ret == CommonConstants::COMMON_SUCCESS) {
        udid = CommonConstants::EMPTY_STRING;
    }
    return ret;
}

// ---------------------------------------------------------------------------
// DeviceManager
// ---------------------------------------------------------------------------

int32_t DeviceManager::InitDevice()
{
    std::lock_guard<std::mutex> lock(g_initMutex);
    if (g_initialized) {
        return CommonConstants::COMMON_SUCCESS;
    }
    /* 与上游不同点（见 docs/api.md）：初始化即校验存储，尽早暴露不可用问题。 */
    int32_t ret = MapKvPrepareResult(IotcKvPrepareRootDir());
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("DeviceManager::InitDevice prepare kv root failed, ret=%{public}d", ret);
        return ret;
    }
    g_initialized = true;
    return CommonConstants::COMMON_SUCCESS;
}

int32_t DeviceManager::ReleaseDevice()
{
    std::lock_guard<std::mutex> lock(g_initMutex);
    if (!g_initialized) {
        return CommonConstants::COMMON_SUCCESS;
    }
    IotDeviceAddAdapter::GetInstance().StopScanDevice();
    IotCoapControlManager::GetInstance().UnsubscribeCoapEvent();
    IotCoapControlManager::GetInstance().UnsubscribeConnectStateEvent();
    IotCoapControlManager::GetInstance().CleanTempData();
    IotDeviceAddCache::GetInstance().ClearCache();
    g_initialized = false;
    return CommonConstants::COMMON_SUCCESS;
}

void DeviceManager::StartScanDevice(const ScanRequest& request,
    std::shared_ptr<DeviceScanCallback> callback)
{
    if (!callback) {
        IOTC_LOGE("DeviceManager::StartScanDevice callback is null");
        return;
    }
    if (!g_initialized) {
        callback->OnFailure(static_cast<int32_t>(ErrorCode::ERR_CODE_SERVICE_INVALID),
            "DeviceManager not initialized; call InitDevice first");
        return;
    }
    /* 无本地 IP 时扫描报失败（见 docs/porting-notes.md 第 11 节）：本机没有任何可用本地 IP 且
     * 请求带 CoAP 扫描位时，CoAP 扫描链起不来——上游此场景静默跳过每轮探测、
     * 整轮靠倒计时收尾，调用方只看到「扫完 0 台」，无从提示「未联网」。这里在
     * 入口同步报失败（1039）：失败立即到达，界面能直接给出「当前未打开 Wi-Fi」。
     * 带扫描位守卫是为了不动「不含 CoAP 位的请求报 1006」的既有语义
     * （api.md 能力一）；刻意放在装配层而不是移植的扫描链内：链内经
     * ScanAdapter 报失败会同步重入 StopDeviceScan（复位 totalScan_），让
     * StartDeviceScan 末尾「无匹配扫描链路」的 1006 兜底再补一条失败（上板
     * 验收 2026-12-09 09:08 实证）；此处直接回调调用方，单条失败、零重入。
     * 轮次中途丢 IP 不在此路径（那轮照常收尾），只有发起时就没有才报失败。 */
    if ((static_cast<uint32_t>(request.scanType) & static_cast<uint32_t>(ScanProtocol::COAP)) != 0 &&
        IotNetUtils::GetLocalIp().empty()) {
        IOTC_LOGE("DeviceManager::StartScanDevice local ip is unavailable, report scan failure");
        callback->OnFailure(CommonConstants::IOTC_SCAN_ERR_NO_LOCAL_IP, "no local ip for coap scan");
        return;
    }
    /* 与上游服务端（iotc_management_server.cpp）一致：扫描次数 5、间隔 2000ms。 */
    DeviceScanEntity entity;
    entity.mScanTime = static_cast<int32_t>(request.duration);
    entity.mScanType = static_cast<int32_t>(request.scanType);
    entity.mScanCount = 5;
    entity.mScanInterval = 2000;
    IotDeviceAddAdapter::GetInstance().StartScanDevice(entity, callback);
}

void DeviceManager::StopScanDevice()
{
    if (!g_initialized) {
        IOTC_LOGW("DeviceManager::StopScanDevice not initialized");
        return;
    }
    IotDeviceAddAdapter::GetInstance().StopScanDevice();
}

void DeviceManager::ClearScanCache()
{
    if (!g_initialized) {
        IOTC_LOGW("DeviceManager::ClearScanCache not initialized");
        return;
    }
    /* 移除设备（凭据纪元边界）时清扫描缓存，语义与 ReleaseDevice
     * 里的清缓存一致，但不做退订/停扫描——单设备移除不该影响其它设备。 */
    IOTC_LOGI("DeviceManager::ClearScanCache");
    IotDeviceAddCache::GetInstance().ClearCache();
}

void DeviceManager::ConnectDevice(const ConnectRequest& request,
    std::shared_ptr<DeviceConnectCallback> callback)
{
    if (!callback) {
        IOTC_LOGE("DeviceManager::ConnectDevice callback is null");
        return;
    }
    if (!g_initialized) {
        callback->OnFailure(static_cast<int32_t>(ErrorCode::ERR_CODE_SERVICE_INVALID),
            "DeviceManager not initialized; call InitDevice first");
        return;
    }
    std::string jsonStr = SerializeConnectRequest(request);
    if (jsonStr.empty()) {
        callback->OnFailure(CommonConstants::COMMON_PARAMETER_INVALID, "connect params invalid");
        return;
    }
    auto connectCallback = std::make_shared<BaseCallbackImpl>();
    connectCallback->onResultFunc = [callback, request](int32_t code, const std::string& data,
        const std::string& msg) {
        IOTC_LOGI("DeviceManager::ConnectDevice ret %{public}d", code);
        (void)data;
        if (code != CommonConstants::COMMON_SUCCESS) {
            callback->OnFailure(code, msg);
            return;
        }
        auto session = std::make_shared<ConnectSession>(request.udid, request.connectType);
        callback->OnDeviceConnect(session);
    };
    int32_t ret = IotDeviceControlAdapter::GetInstance().StartConnectDevice(jsonStr, connectCallback);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("DeviceManager::ConnectDevice failed %{public}d", ret);
    }
}

void DeviceManager::ConfigureNetwork(const ConfigureNetworkRequest& request,
    std::shared_ptr<BaseCallback> callback)
{
    if (!callback) {
        IOTC_LOGE("DeviceManager::ConfigureNetwork callback is null");
        return;
    }
    if (!g_initialized) {
        callback->OnResult(static_cast<int32_t>(ErrorCode::ERR_CODE_SERVICE_INVALID), "",
            "DeviceManager not initialized; call InitDevice first");
        return;
    }
    ConfigureNetworkRequest effective = request;
    /* 凭据来源接缝：调用方未带凭据时向已装配的签发方要，
     * 凭据签发后按同一协议流程交付；自带完整凭据（云平台路径 / 固定凭据测试）
     * 则不咨询签发方，与上游行为一致。四个字段任一非空即视为调用方自带凭据
     * （不完整的凭据交给适配层校验去拒，不静默换发）。 */
    if (effective.authInfo.devId.empty() && effective.authInfo.authCode.empty() &&
        effective.authInfo.authCodeId.empty() && effective.authInfo.uidHash.empty()) {
        auto issuer = GetCredentialIssuer();
        if (!issuer) {
            IOTC_LOGE("DeviceManager::ConfigureNetwork no credential issuer installed");
            callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "",
                "no credential issuer installed; supply authInfo or install an issuer");
            return;
        }
        DeviceInfo deviceInfo;
        if (!IotDeviceAddCache::GetInstance().GetIotDeviceInfoFromCache(effective.udid, deviceInfo)) {
            IOTC_LOGE("DeviceManager::ConfigureNetwork device is not in scan cache");
            callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED, "",
                "device not found by scanning; scan before pairing");
            return;
        }
        if (!issuer->IssueCredential(deviceInfo, effective.authInfo)) {
            IOTC_LOGE("DeviceManager::ConfigureNetwork issuer declined");
            callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "",
                "credential issuer declined");
            return;
        }
    }
    std::string jsonStr = SerializeConfigureNetworkRequest(effective);
    if (jsonStr.empty()) {
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "configure network params invalid");
        return;
    }
    /* 上游经 services 层透传回调（进度/成功/失败码不做改写）；本层同样透传。 */
    int32_t ret = IotDeviceControlAdapter::GetInstance().StartConfigureNetwork(jsonStr, callback);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("DeviceManager::ConfigureNetwork failed %{public}d", ret);
    }
}

} // namespace IotcManagement
} // namespace OHOS
