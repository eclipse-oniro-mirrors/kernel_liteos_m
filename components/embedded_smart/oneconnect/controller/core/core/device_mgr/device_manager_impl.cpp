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

#include "device_manager_impl.h"
#ifdef IOTC_BLE_SUPPORT
#include "adv_ble_manager.h"
#endif
#include "common_util.h"
#include "iotc_device_add_cache.h"
#include "iotc_json_object.h"
#include "iotc_log.h"
#include "iotc_constants.h"
#include "iotc_management_def.h"
#include <cstdlib>
#include <memory>
#include <string>

namespace OHOS {
namespace IotcManagement {
namespace {
#ifdef IOTC_BLE_SUPPORT
bool ParseSubscribeType(const std::string& tag, uint32_t& subscribeType)
{
    size_t pos = tag.rfind('_');
    if (pos == std::string::npos || pos + 1 >= tag.size()) {
        return false;
    }
    std::string typeStr = tag.substr(pos + 1);
    char* end = nullptr;
    unsigned long type = std::strtoul(typeStr.c_str(), &end, 10);
    if (end == nullptr || *end != '\0') {
        return false;
    }
    if (type != CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT &&
        type != CommonConstants::SUBSCRIBE_TYPE_STATE_REPORT) {
        return false;
    }
    subscribeType = static_cast<uint32_t>(type);
    return true;
}

std::string BuildBleStateResponse(const std::string& mac, int32_t state)
{
    IotcJsonObject* rootJson = IotcJsonObject::CreateObject();
    if (rootJson == nullptr || rootJson->GetJsonObject() == nullptr) {
        if (rootJson != nullptr) {
            delete rootJson;
        }
        return std::string("{\"") + CommonConstants::NEW_STATUS + "\":" + std::to_string(state) + "}";
    }
    rootJson->AddString2Obj("mac", mac);
    rootJson->AddNumber2Obj(CommonConstants::NEW_STATUS, state);
    std::string response = rootJson->Print2String();
    rootJson->DeleteJson();
    delete rootJson;
    return response;
}

std::string BuildBleStatusResponse(int32_t status)
{
    IotcJsonObject* rootJson = IotcJsonObject::CreateObject();
    if (rootJson == nullptr || rootJson->GetJsonObject() == nullptr) {
        if (rootJson != nullptr) {
            delete rootJson;
        }
        return std::string("{\"") + CommonConstants::STATUS + "\":" + std::to_string(status) + "}";
    }
    rootJson->AddNumber2Obj(CommonConstants::STATUS, status);
    std::string response = rootJson->Print2String();
    rootJson->DeleteJson();
    delete rootJson;
    return response;
}

std::string BuildBleMtuResponse(int32_t mtu, int32_t status)
{
    IotcJsonObject* rootJson = IotcJsonObject::CreateObject();
    if (rootJson == nullptr || rootJson->GetJsonObject() == nullptr) {
        if (rootJson != nullptr) {
            delete rootJson;
        }
        return std::string("{\"") + CommonConstants::MTU + "\":" + std::to_string(mtu) + ",\"" +
            CommonConstants::STATUS + "\":" + std::to_string(status) + "}";
    }
    rootJson->AddNumber2Obj(CommonConstants::MTU, mtu);
    rootJson->AddNumber2Obj(CommonConstants::STATUS, status);
    std::string response = rootJson->Print2String();
    rootJson->DeleteJson();
    delete rootJson;
    return response;
}

class DeviceBleReportCallback : public BleReportCallback {
public:
    DeviceBleReportCallback(uint32_t subscribeType, std::shared_ptr<BaseCallback> callback)
        : subscribeType_(subscribeType), callback_(callback)
    {
    }

    void OnCharacteristicChanged(const std::vector<uint8_t>& bleTransData) override
    {
        if (subscribeType_ != CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT || !callback_) {
            return;
        }
        callback_->OnResult(BLE_CONSTANTS::BLE_EVENT_ON_CHARACTERISTIC_DATA_CHANGE,
            CommonUtil::Uint8ArrayToString(bleTransData), CommonConstants::EMPTY_STRING);
    }

    void OnCharacteristicRead(const std::string& bleTransData) override
    {
        if (subscribeType_ != CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT || !callback_) {
            return;
        }
        callback_->OnResult(BLE_CONSTANTS::BLE_EVENT_ON_CHARACTERISTIC_READ,
            bleTransData, CommonConstants::EMPTY_STRING);
    }

    void OnCharacteristicWrite(const std::string& bleTransData) override
    {
        if (subscribeType_ != CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT || !callback_) {
            return;
        }
        callback_->OnResult(BLE_CONSTANTS::BLE_EVENT_ON_CHARACTERISTIC_WRITE,
            BuildBleStatusResponse(std::atoi(bleTransData.c_str())), CommonConstants::EMPTY_STRING);
    }

    void OnConnectionStateChange(const std::string& mac, int32_t newStatus) override
    {
        if (subscribeType_ != CommonConstants::SUBSCRIBE_TYPE_STATE_REPORT || !callback_) {
            return;
        }
        callback_->OnResult(BLE_CONSTANTS::BLE_EVENT_ON_CONNECT_CHANGE,
            BuildBleStateResponse(mac, newStatus), CommonConstants::EMPTY_STRING);
    }

    void OnServicesDiscovered(int32_t status) override
    {
        if (subscribeType_ != CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT || !callback_) {
            return;
        }
        callback_->OnResult(BLE_CONSTANTS::BLE_EVENT_ON_SERVICE_DISCOVERY,
            BuildBleStatusResponse(status), CommonConstants::EMPTY_STRING);
    }

    void OnMtuChanged(int32_t mtu, int32_t status) override
    {
        if (subscribeType_ != CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT || !callback_) {
            return;
        }
        callback_->OnResult(BLE_CONSTANTS::BLE_EVENT_ON_MTU_CHANGE,
            BuildBleMtuResponse(mtu, status), CommonConstants::EMPTY_STRING);
    }

private:
    uint32_t subscribeType_ = CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT;
    std::shared_ptr<BaseCallback> callback_;
};
#endif
} // namespace

DeviceManagerImpl& DeviceManagerImpl::GetInstance()
{
    static DeviceManagerImpl instance;
    return instance;
}

#ifdef IOTC_BLE_SUPPORT
void DeviceManagerImpl::ConnectIotBleDevice(const IotCustomInfoParam& params,const DeviceInfo& deviceInfo,
    std::shared_ptr<BaseCallback> callback)
{
    IotBleControlManager::GetInstance().ConnectIotBleDevice(params, deviceInfo, callback);
}
#endif

#ifdef IOTC_WIFI_SUPPORT
void DeviceManagerImpl::ConnectIotWifiDevice(const IotCustomInfoParam& params,const DeviceInfo& deviceInfo,
    std::shared_ptr<BaseCallback> callback)
{
    IotWifiControlManager::GetInstance().ConnectDevice(params, deviceInfo, callback);
}

void DeviceManagerImpl::StartWifiConfigNet(const WifiConfigNetParam& params, const DeviceInfo& deviceInfo,
    std::shared_ptr<BaseCallback> callback)
{
    IotWifiControlManager::GetInstance().StartWifiConfigNet(params, deviceInfo, callback);
}
#endif

#ifdef IOTC_COAP_SUPPORT
void DeviceManagerImpl::StartCoapConfigNet(const WifiConfigNetParam& params, const DeviceInfo& deviceInfo,
    std::shared_ptr<BaseCallback> callback)
{
    IotCoapControlManager::GetInstance().StartCoapConfigNet(params, deviceInfo, callback);
}

void DeviceManagerImpl::ConnectIotCoapDevice(const IotCustomInfoParam& params,const DeviceInfo& deviceInfo,
    std::shared_ptr<BaseCallback> callback)
{
    IotCoapControlManager::GetInstance().ConnectDevice(params, deviceInfo, callback);
}
#endif

#ifdef IOTC_BLE_SUPPORT
void DeviceManagerImpl::DisconnectBleDevice(const std::string& bleMac)
{
    IotBleControlManager::GetInstance().DisconnectBleDevice(bleMac);
}
#endif

#ifdef IOTC_WIFI_SUPPORT
void DeviceManagerImpl::ReleaseWifiConnect(const std::string& udid)
{
    DeviceInfo deviceInfo;
    if (!IotDeviceAddCache::GetInstance().GetIotDeviceInfoFromCache(udid, deviceInfo)) {
        IOTC_LOGW("ReleaseWifiConnect device info is null");
        return;
    }
    IotWifiControlManager::GetInstance().ReleaseConnect(deviceInfo);
}
#endif

#ifdef IOTC_COAP_SUPPORT
void DeviceManagerImpl::ReleaseCoapConnect(const std::string& udid)
{
    DeviceInfo deviceInfo;
    if (!IotDeviceAddCache::GetInstance().GetIotDeviceInfoFromCache(udid, deviceInfo)) {
        IOTC_LOGW("ReleaseCoapConnect device info is null");
        return;
    }
    IotCoapControlManager::GetInstance().ReleaseConnect(deviceInfo);
}
#endif

#ifdef IOTC_BLE_SUPPORT
void DeviceManagerImpl::SendIotBleCommand(const IotCustomInfoParam& params, std::shared_ptr<BaseCallback> callback)
{
    IotBleControlManager::GetInstance().SendIotBleCommand(params, callback);
}
#endif

#ifdef IOTC_COAP_SUPPORT
void DeviceManagerImpl::SendIotCoapCommand(const IotCustomInfoParam& params, const DeviceInfo& deviceInfo,
    std::shared_ptr<BaseCallback> callback)
{   
    if (!callback) {
        IOTC_LOGE("callback is invalid");
        return;
    }
#ifdef IOTC_WIFI_SUPPORT
    if (params.connectType == ScanAttribute::SCAN_WIFI) {
        IotWifiControlManager::GetInstance().SendIotCoapCommand(deviceInfo, params, callback);
    } else if (params.connectType == ScanAttribute::SCAN_COAP) {
#else
    if (params.connectType == ScanAttribute::SCAN_COAP) {
#endif
        IotCoapControlManager::GetInstance().SendIotCoapCommand(deviceInfo, params, callback);
    } else {
        IOTC_LOGE("SendIotCoapCommand invalid connectType");
    }
}
#endif

#ifdef IOTC_BLE_SUPPORT
void DeviceManagerImpl::SubscribeBleEvent(const std::string& tag, const std::string& bleMac, const std::string& prodId,
        std::shared_ptr<BaseCallback> callback)
{
    (void)prodId;
    if (tag.empty() || bleMac.empty() || !callback) {
        IOTC_LOGE("SubscribeBleEvent param is invalid");
        if (callback) {
            callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid ble subscribe param");
        }
        return;
    }
    uint32_t subscribeType = CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT;
    if (!ParseSubscribeType(tag, subscribeType)) {
        IOTC_LOGE("SubscribeBleEvent invalid subscribeType");
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid subscribeType");
        return;
    }
    auto reportCallback = std::make_shared<DeviceBleReportCallback>(subscribeType, callback);
    AdvBleManager::SubscribeBleEvent(tag, bleMac, reportCallback);
    if (subscribeType == CommonConstants::SUBSCRIBE_TYPE_STATE_REPORT) {
        int32_t state = AdvBleManager::IsBleWritableState(bleMac) ? static_cast<int32_t>(ConnectState::CONNECTED) :
            static_cast<int32_t>(ConnectState::DISCONNECTED);
        callback->OnResult(BLE_CONSTANTS::BLE_EVENT_ON_CONNECT_CHANGE,
            BuildBleStateResponse(bleMac, state), CommonConstants::EMPTY_STRING);
    }
}
    
void DeviceManagerImpl::UnsubscribeBleEvent(const std::string& tag, const std::string& bleMac)
{
    if (tag.empty() || bleMac.empty()) {
        IOTC_LOGW("UnsubscribeBleEvent param is invalid");
        return;
    }
    uint32_t subscribeType = CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT;
    if (!ParseSubscribeType(tag, subscribeType)) {
        IOTC_LOGW("UnsubscribeBleEvent invalid subscribeType");
        return;
    }
    AdvBleManager::UnsubscribeBleEvent(tag, bleMac);
}
#endif

#ifdef IOTC_COAP_SUPPORT
void DeviceManagerImpl::SubscribeCoapEvent(const DeviceInfo& deviceInfo, uint32_t connectType,
    std::shared_ptr<BaseCallback> callback)
{
#ifdef IOTC_WIFI_SUPPORT
    if (connectType == ScanAttribute::SCAN_WIFI) {
        IotWifiControlManager::GetInstance().SubscribeCoapEvent(deviceInfo, callback);
    } else if (connectType == ScanAttribute::SCAN_COAP) {
#else
    if (connectType == ScanAttribute::SCAN_COAP) {
#endif
        IotCoapControlManager::GetInstance().SubscribeCoapEvent(deviceInfo, callback);
    } else if (callback) {
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid connectType");
    }
}
    
void DeviceManagerImpl::UnsubscribeCoapEvent(const uint32_t connectType)
{
#ifdef IOTC_WIFI_SUPPORT
    if (connectType == ScanAttribute::SCAN_WIFI) {
        IotWifiControlManager::GetInstance().UnsubscribeCoapEvent();
    } else if (connectType == ScanAttribute::SCAN_COAP) {
#else
    if (connectType == ScanAttribute::SCAN_COAP) {
#endif
        IotCoapControlManager::GetInstance().UnsubscribeCoapEvent();
    }
}

void DeviceManagerImpl::SubscribeCoapConnectStateEvent(const DeviceInfo& deviceInfo, uint32_t connectType,
    std::shared_ptr<BaseCallback> callback)
{
#ifdef IOTC_WIFI_SUPPORT
    if (connectType == ScanAttribute::SCAN_WIFI) {
        IotWifiControlManager::GetInstance().SubscribeConnectStateEvent(deviceInfo, callback);
    } else if (connectType == ScanAttribute::SCAN_COAP) {
#else
    if (connectType == ScanAttribute::SCAN_COAP) {
#endif
        IotCoapControlManager::GetInstance().SubscribeConnectStateEvent(deviceInfo, callback);
    } else if (callback) {
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid connectType");
    }
}
    
void DeviceManagerImpl::UnSubscribeCoapConnectStateEvent(const uint32_t connectType)
{
#ifdef IOTC_WIFI_SUPPORT
    if (connectType == ScanAttribute::SCAN_WIFI) {
        IotWifiControlManager::GetInstance().UnsubscribeConnectStateEvent();
    } else if (connectType == ScanAttribute::SCAN_COAP) {
#else
    if (connectType == ScanAttribute::SCAN_COAP) {
#endif
        IotCoapControlManager::GetInstance().UnsubscribeConnectStateEvent();
    }
}
#endif


} // namespace IotcManagement
} // namespace OHOS
