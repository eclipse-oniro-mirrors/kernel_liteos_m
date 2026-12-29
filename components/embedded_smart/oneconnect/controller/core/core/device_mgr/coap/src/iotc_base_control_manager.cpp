/*
 * Copyright (c) 2025-2025 Huawei Device Co., Ltd.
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

#include "iotc_base_control_manager.h"
#include <memory>
#include <new>
#include <string>
#include <vector>
#include "iotc_log.h"
#include "iotc_constants.h"
#include "iotc_coap_constant.h"
#include "local_coap_client.h"
#include "base_entity_model.h"
#include "common_util.h"
#include "crypto_base64.h"
#include "iotc_json_object.h"
#include "inner_callback.h"
/* 移植适配（见 docs/porting-notes.md）：上游在 IOTC_WIFI_SUPPORT 下经
 * wifi_utils.h 取本机 IP；改为可移植的网卡提供方，Wi-Fi 与以太网都覆盖。 */
#include "iot_net_utils.h"

namespace OHOS {
namespace IotcManagement {
IotBaseControlManager::IotBaseControlManager()
{
}

int32_t IotBaseControlManager::ConnectDevice(const IotCustomInfoParam& params, const DeviceInfo& deviceInfo,
    std::shared_ptr<BaseCallback> callback)
{
    if (!callback) {
        IOTC_LOGE("ConnectDevice callback is null");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    if (!params.authInfo.authCodeId.empty()) {
        ConnectDeviceByAuth(deviceInfo, params.authInfo, callback);
        return CommonConstants::COMMON_SUCCESS;
    }
    if (!params.pinCode.empty()) {
        ConnectDeviceByPinCode(deviceInfo, params.udid, params.pinCode, callback);
        return CommonConstants::COMMON_SUCCESS;
    }
    IOTC_LOGE("pinCode or authInfo does not exist");
    callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "",
      "pinCode or authInfo does not exist");
    return CommonConstants::COMMON_PARAMETER_INVALID;
}

int32_t IotBaseControlManager::SendIotCoapCommand(const DeviceInfo& device, const IotCustomInfoParam& params,
    std::shared_ptr<BaseCallback> callback)
{
    if (!callback) {
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    IOTC_LOGI("SendIotCoapCommand udid = %{public}s", params.udid.c_str());
    if (!IsConnectedDevice(device)) {
        IOTC_LOGW("Device is not connected");
        callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED, "", "Device Not Connected");
        return CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED;
    }
    auto builder = GetCommandBuilder(device, params);
    if (!builder) {
        InvalidateSession(device);
        callback->OnResult(CommonConstants::COMMON_ERR_MEMORY, "", "GetCommandBuilder failed");
        return CommonConstants::COMMON_ERR_MEMORY;
    }
    auto localCoapClient = std::make_shared<LocalCoapClient>();
    if (!localCoapClient) {
        IOTC_LOGE("create LocalCoapClient failed");
        callback->OnResult(CommonConstants::COMMON_ERR_MEMORY, "", "build LocalCoapClient failed");
        return CommonConstants::COMMON_ERR_MEMORY;
    }
    auto innerCallback = [this, device, callback](std::shared_ptr<BaseEntityModel> entity) {
        if (!entity) {
            IOTC_LOGW("SendIotCoapCommand response entity is null");
            InvalidateSession(device);
            callback->OnResult(CommonConstants::COMMON_FAILED, "", "response entity is null");
            return;
        }
        if (entity->errorCode != CommonConstants::COMMON_SUCCESS) {
            IOTC_LOGW("COAP_SESSION_DIAG command transport failed ret=%{public}d; "
                "invalidate local session and require reconnect", entity->errorCode);
            InvalidateSession(device);
            callback->OnResult(entity->errorCode, entity->responseData,
                "CoAP session invalidated; reconnect required");
            return;
        }
        callback->OnResult(entity->errorCode, entity->responseData, "");
    };
    localCoapClient->Post(builder, innerCallback);
    return CommonConstants::COMMON_SUCCESS;
}

void IotBaseControlManager::InvalidateSession(const DeviceInfo& device)
{
    RemoveSession(device.udid);
}

int32_t IotBaseControlManager::SubscribeCoapEvent(const DeviceInfo& device, std::shared_ptr<BaseCallback> callback)
{
    if (!callback) {
        IOTC_LOGE("SubscribeCoapEvent callback is null");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    auto structure = GetSessionStructure(device.udid);
    if (!structure) {
        IOTC_LOGW("SubscribeCoapEvent device is not connected");
        callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED, "", "Device Not Connected");
        return CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED;
    }

    /* 移植适配：原为 WifiUtils::GetInstance().GetConnectionWifiIp()，且仅在
     * IOTC_WIFI_SUPPORT 下生效；现对 Wi-Fi 与以太网统一取本机 IP。
     * Keep the report socket on the interface that reaches the device. */
    const std::string listenIp = IotNetUtils::GetLocalIp();
    if (listenIp.empty()) {
        IOTC_LOGE("COAP_EVENT_SERVER_DIAG local IP is unavailable");
        callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_COAP_SERVER_START, "",
            "local IP is unavailable");
        return CommonConstants::IOTC_CONNECT_ERR_COAP_SERVER_START;
    }

    std::string expectedPeerIp = device.baseUrl;
    {
        std::lock_guard<std::mutex> lock(eventMutex_);
        dataReportCallback_ = callback;
        eventCallbackMap_[device.udid] = callback;
        if (!device.baseUrl.empty()) {
            eventDeviceIpMap_[device.baseUrl] = device.udid;
        }
        if (!expectedPeerIp.empty()) {
            eventDeviceIpMap_[expectedPeerIp] = device.udid;
        }
    }
    if (coapServer_ && coapServerBindIp_ != listenIp) {
        IOTC_LOGI("COAP_EVENT_SERVER_DIAG rebind oldIp=%{public}s newIp=%{public}s",
            coapServerBindIp_.c_str(), listenIp.c_str());
        (void)coapServer_->Stop();
        coapServer_.reset();
        coapServerBindIp_.clear();
    }
    if (!coapServer_) {
        coapServer_ = std::unique_ptr<CoapServer>(new (std::nothrow) CoapServer());
        if (!coapServer_) {
            callback->OnResult(CommonConstants::COMMON_ERR_MEMORY, "", "create coap server failed");
            return CommonConstants::COMMON_ERR_MEMORY;
        }
        IOTC_LOGI("COAP_EVENT_SERVER_DIAG bind localIp=%{public}s port=%{public}d", listenIp.c_str(),
            CoapCommon::DEFAULT_COAP_PORT);
        if (coapServer_->SetAddr(listenIp, std::to_string(CoapCommon::DEFAULT_COAP_PORT)) != 0) {
            callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_COAP_SERVER_START, "",
                "set coap server address failed");
            coapServer_.reset();
            return CommonConstants::IOTC_CONNECT_ERR_COAP_SERVER_START;
        }
        coapServerBindIp_ = listenIp;
    }
    coapServer_->SetResourceHandler(CoapCommon::COAP_DATA_CHANGE_RESOURCE,
        [this](const std::string& payload, const std::string& srcIp) {
            std::string udid = FindEventUdidByIp(srcIp);
            if (udid.empty()) {
                IOTC_LOGW("DataChange report source not subscribed, srcIp=%{public}s", srcIp.c_str());
                return CoapCommon::COAP_FAILED_RESPONSE;
            }
            return HandleCoapEventReport(udid, payload);
        });


    if (coapServer_->GetStatus() == static_cast<int32_t>(CoapServerStatus::STATUS_RUNNING)) {
        return CommonConstants::COMMON_SUCCESS;
    }
    if (coapServer_->AddResource(CoapCommon::COAP_DATA_CHANGE_RESOURCE) != 0 ||
        coapServer_->Start() != 0) {
        callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_COAP_SERVER_START, "", "start coap server failed");
        coapServer_.reset();
        coapServerBindIp_.clear();
        return CommonConstants::IOTC_CONNECT_ERR_COAP_SERVER_START;
    }
    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotBaseControlManager::UnsubscribeCoapEvent()
{
    {
        std::lock_guard<std::mutex> lock(eventMutex_);
        dataReportCallback_ = nullptr;
    eventCallbackMap_.clear();
    eventDeviceIpMap_.clear();
    }
    if (coapServer_) {
        coapServer_->Stop();
        coapServer_.reset();
        coapServerBindIp_.clear();
    }
    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotBaseControlManager::SubscribeConnectStateEvent(const DeviceInfo& device, std::shared_ptr<BaseCallback> callback)
{
    if (!callback) {
        IOTC_LOGE("SubscribeConnectStateEvent callback is null");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    {
        std::lock_guard<std::mutex> lock(eventMutex_);
        connectStateCallback_ = callback;
    }
    int32_t state = IsConnectedDevice(device) ? static_cast<int32_t>(ConnectState::CONNECTED) :
        static_cast<int32_t>(ConnectState::DISCONNECTED);
    std::string response = std::string("{\"newStatus\":") + std::to_string(state) + "}";
    callback->OnResult(IOT_COAP_CONSTANTS::AP_EVENT_ON_CONNECT_CHANGE, response, "");
    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotBaseControlManager::UnsubscribeConnectStateEvent()
{
    {
        std::lock_guard<std::mutex> lock(eventMutex_);
        connectStateCallback_ = nullptr;
    }
    return CommonConstants::COMMON_SUCCESS;
}

std::string IotBaseControlManager::HandleCoapEventReport(const std::string& udid, const std::string& payload)
{
    std::shared_ptr<SessionStructure> structure;
    {
        std::lock_guard<std::mutex> lock(sessionMapMutex_);
        structure = GetSessionStructure(udid);
    }
    if (!structure || !structure->decoder_) {
        IOTC_LOGE("HandleCoapEventReport session is invalid");
        return CoapCommon::COAP_FAILED_RESPONSE;
    }
    std::vector<uint8_t> encryptedBytes = CryptoBase64::Decode(payload);
    if (encryptedBytes.empty()) {
        IOTC_LOGE("HandleCoapEventReport base64 decode failed");
        std::shared_ptr<BaseCallback> errCb;
        {
            std::lock_guard<std::mutex> lock(eventMutex_);
            errCb = dataReportCallback_;
        }
        if (errCb) {
            errCb->OnResult(CommonConstants::COMMON_FAILED, "", "base64 decode failed");
        }
        return CoapCommon::COAP_FAILED_RESPONSE;
    }
    std::vector<uint8_t> decryptedBytes = structure->decoder_->DecryptData(encryptedBytes);
    if (decryptedBytes.empty()) {
        IOTC_LOGE("HandleCoapEventReport decrypt failed");
        std::shared_ptr<BaseCallback> errCb;
        {
            std::lock_guard<std::mutex> lock(eventMutex_);
            errCb = dataReportCallback_;
        }
        if (errCb) {
            errCb->OnResult(CommonConstants::COMMON_FAILED, "", "decrypt failed");
        }
        return CoapCommon::COAP_FAILED_RESPONSE;
    }
    std::string decryptedStr = CommonUtil::Uint8ArrayToString(decryptedBytes);
    IotcJsonObject* jsonObj = IotcJsonObject::Parse(decryptedStr);
    if (jsonObj == nullptr || jsonObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("HandleCoapEventReport json parse failed");
        if (jsonObj != nullptr) {
            delete jsonObj;
        }
        std::shared_ptr<BaseCallback> errCb;
        {
            std::lock_guard<std::mutex> lock(eventMutex_);
            errCb = dataReportCallback_;
        }
        if (errCb) {
            errCb->OnResult(CommonConstants::COMMON_FAILED, decryptedStr, "json parse failed");
        }
        return CoapCommon::COAP_FAILED_RESPONSE;
    }
    jsonObj->DeleteJson();
delete jsonObj;
    if (!structure->coapSession_) {
        IOTC_LOGW("HandleCoapEventReport coapSession is null, skip notification");
        return structure->responseData_.empty() ? CoapCommon::COAP_OK_RESPONSE : structure->responseData_;
    }
    if (!structure->coapSession_->IsReportData(decryptedStr)) {
        IOTC_LOGI("HandleCoapEventReport duplicate report data");
        return structure->responseData_.empty() ? CoapCommon::COAP_OK_RESPONSE : structure->responseData_;
    }
    std::shared_ptr<BaseCallback> callback;
    {
        std::lock_guard<std::mutex> lock(eventMutex_);
        auto it = eventCallbackMap_.find(udid);
        callback = (it != eventCallbackMap_.end()) ? it->second : dataReportCallback_;
    }
    if (callback) {
        callback->OnResult(IOT_COAP_CONSTANTS::AP_EVENT_ON_CHARACTERISTIC_DATA_CHANGE, decryptedStr, "");
    }
    return structure->responseData_.empty() ? CoapCommon::COAP_OK_RESPONSE : structure->responseData_;
}


void IotBaseControlManager::AddSessionStructure(const std::string& udid, std::shared_ptr<SessionStructure> structure)
{
    if (udid.empty()) {
        IOTC_LOGW("IotBaseControlManager::AddSessionStructure udid is empty");
        return;
    }
    {
        std::lock_guard<std::mutex> lock(sessionMapMutex_);
        sessionMap_[udid] = structure;
    }
}

void IotBaseControlManager::RemoveSession(const std::string& udid)
{
    if (udid.empty()) {
        IOTC_LOGW("IotBaseControlManager::RemoveSession udid is empty");
        return;
    }
    {
        std::lock_guard<std::mutex> lock(sessionMapMutex_);
        if (sessionMap_.find(udid) != sessionMap_.end()) {
            sessionMap_.erase(udid);
        }
    }
    {
        std::lock_guard<std::mutex> lock(eventMutex_);
        eventCallbackMap_.erase(udid);
        for (auto iter = eventDeviceIpMap_.begin(); iter != eventDeviceIpMap_.end();) {
            if (iter->second == udid) {
                iter = eventDeviceIpMap_.erase(iter);
            } else {
                ++iter;
            }
        }
    }
}

std::shared_ptr<SessionStructure> IotBaseControlManager::GetSessionStructure(const std::string& udid)
{
    if (udid.empty()) {
        IOTC_LOGW("IotBaseControlManager::GetSessionStructure udid is empty");
        return nullptr;
    }
    if (sessionMap_.find(udid) == sessionMap_.end()) {
        return nullptr;
    }
    auto sessionParam = sessionMap_[udid];
    if (sessionParam == nullptr) {
        sessionMap_.erase(udid);
        return nullptr;
    }
    return sessionParam;
}

void IotBaseControlManager::ReleaseConnect(const DeviceInfo& device)
{
    IOTC_LOGI("IotBaseControlManager::ReleaseConnect");
    std::string udid = device.udid;
    if (udid.empty()) {
        IOTC_LOGW("IotBaseControlManager::ReleaseConnect udid is empty");
        return;
    }
    RemoveSession(udid);
    CleanDeviceData(device);
}

void IotBaseControlManager::CleanTempData()
{
    IOTC_LOGI("IotBaseControlManager::CleanTempData");
    {
        std::lock_guard<std::mutex> lock1(sessionMapMutex_);
        sessionMap_.clear();
    }
    {
        std::lock_guard<std::mutex> lock2(eventMutex_);
    eventCallbackMap_.clear();
    eventDeviceIpMap_.clear();
    }
}

std::string IotBaseControlManager::FindEventUdidByIp(const std::string& srcIp) const
{
    if (srcIp.empty()) {
        return "";
    }
    std::lock_guard<std::mutex> lock(eventMutex_);
    auto iter = eventDeviceIpMap_.find(srcIp);
    if (iter != eventDeviceIpMap_.end()) {
        return iter->second;
    }
    for (const auto& item : eventDeviceIpMap_) {
        if (item.first.find(srcIp) != std::string::npos || srcIp.find(item.first) != std::string::npos) {
            return item.second;
        }
    }
    return "";
}
} // namespace IotcManagement
} // namespace OHOS
