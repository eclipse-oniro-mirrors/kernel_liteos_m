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

#ifndef IOTC_DEVICE_MANAGER_IMPL_H
#define IOTC_DEVICE_MANAGER_IMPL_H

#include <string>
#include <memory>
#ifdef IOTC_BLE_SUPPORT
#include "iotc_ble_control_manager.h"
#endif
#ifdef IOTC_COAP_SUPPORT
#include "iotc_coap_control_manager.h"
#endif
#ifdef IOTC_WIFI_SUPPORT
#include "iotc_wifi_control_manager.h"
#endif
#include "iotc_management.h"

namespace OHOS {
namespace IotcManagement {

class DeviceManagerImpl {
public:
    static DeviceManagerImpl& GetInstance();

#ifdef IOTC_BLE_SUPPORT
    void ConnectIotBleDevice(const IotCustomInfoParam& params, const DeviceInfo& deviceInfo,
        std::shared_ptr<BaseCallback> callback);
#endif
#ifdef IOTC_WIFI_SUPPORT
    void ConnectIotWifiDevice(const IotCustomInfoParam& params, const DeviceInfo& deviceInfo,
        std::shared_ptr<BaseCallback> callback);
    void StartWifiConfigNet(const WifiConfigNetParam& params, const DeviceInfo& deviceInfo,
        std::shared_ptr<BaseCallback> callback);
#endif
#ifdef IOTC_COAP_SUPPORT
    void StartCoapConfigNet(const WifiConfigNetParam& params, const DeviceInfo& deviceInfo,
        std::shared_ptr<BaseCallback> callback);
    void ConnectIotCoapDevice(const IotCustomInfoParam& params, const DeviceInfo& deviceInfo,
        std::shared_ptr<BaseCallback> callback);
#endif

#ifdef IOTC_BLE_SUPPORT
    void DisconnectBleDevice(const std::string& bleMac);
#endif
#ifdef IOTC_WIFI_SUPPORT
    void ReleaseWifiConnect(const std::string& udid);
#endif
#ifdef IOTC_COAP_SUPPORT
    void ReleaseCoapConnect(const std::string& udid);
#endif

#ifdef IOTC_BLE_SUPPORT
    void SendIotBleCommand(const IotCustomInfoParam& params, std::shared_ptr<BaseCallback> callback);
#endif
#ifdef IOTC_COAP_SUPPORT
    void SendIotCoapCommand(const IotCustomInfoParam& params, const DeviceInfo& deviceInfo,
        std::shared_ptr<BaseCallback> callback);
#endif
    
#ifdef IOTC_BLE_SUPPORT
    void SubscribeBleEvent(const std::string& tag, const std::string& bleMac, const std::string& prodId,
        std::shared_ptr<BaseCallback> callback);
    
    void UnsubscribeBleEvent(const std::string& tag, const std::string& bleMac);
#endif

#ifdef IOTC_COAP_SUPPORT
    void SubscribeCoapEvent(const DeviceInfo& deviceInfo, uint32_t connectType, std::shared_ptr<BaseCallback> callback);
    
    void UnsubscribeCoapEvent(const uint32_t connectType);

    void SubscribeCoapConnectStateEvent(const DeviceInfo& deviceInfo, uint32_t connectType,
        std::shared_ptr<BaseCallback> callback);
    
    void UnSubscribeCoapConnectStateEvent(const uint32_t connectType);
#endif

private:
    DeviceManagerImpl() = default;
    ~DeviceManagerImpl() = default;

    DeviceManagerImpl(const DeviceManagerImpl&) = delete;
    DeviceManagerImpl& operator=(const DeviceManagerImpl&) = delete;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_DEVICE_MANAGER_IMPL_H
