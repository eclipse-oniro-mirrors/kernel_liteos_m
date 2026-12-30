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

#ifndef IOTC_DEVICE_CONTROL_ADAPTER_H
#define IOTC_DEVICE_CONTROL_ADAPTER_H

#include <string>
#include <memory>
#include <map>
#include "iotc_device_add_cache.h"
#include "iotc_management_def.h"
#include "iotc_management_callback.h"
#include "device_connect_entity.h"

namespace OHOS {
namespace IotcManagement {

class ICommCallback {
public:
    virtual ~ICommCallback() = default;
    virtual void OnResult(int32_t code, const std::string& msg, const std::string& data) = 0;
};

class IotDeviceControlAdapter {
public:
    static IotDeviceControlAdapter& GetInstance();

    int32_t StartConnectDevice(const std::string& json, std::shared_ptr<BaseCallback> callback);
#ifdef IOTC_COAP_SUPPORT
    int32_t StartConfigureNetwork(const std::string& json, std::shared_ptr<BaseCallback> callback);
#endif
    int32_t DisconnectDevice(const std::string& udid, uint32_t connectType);
    int32_t StartSendCommand(const std::string& params, std::shared_ptr<BaseCallback> callback);
    int32_t Subscribe(const std::string& udid, uint32_t connectType, uint32_t subscribeType,
        std::shared_ptr<BaseCallback> callback);
    int32_t Unsubscribe(const std::string& udid, uint32_t connectType, uint32_t subscribeType);

private:
    IotDeviceControlAdapter() = default;
    ~IotDeviceControlAdapter() = default;

    IotDeviceControlAdapter(const IotDeviceControlAdapter&) = delete;
    IotDeviceControlAdapter& operator=(const IotDeviceControlAdapter&) = delete;

#ifdef IOTC_BLE_SUPPORT
    int32_t StartConnectBleDevice(const IotCustomInfoParam& params, std::shared_ptr<BaseCallback> callback);
#endif
#ifdef IOTC_WIFI_SUPPORT
    int32_t StartConnectWifiDevice(const IotCustomInfoParam& params, std::shared_ptr<BaseCallback> callback);
#endif
#ifdef IOTC_COAP_SUPPORT
    int32_t StartConnectCoapDevice(const IotCustomInfoParam& param, std::shared_ptr<BaseCallback> callback);
#endif

#ifdef IOTC_BLE_SUPPORT
    int32_t StartSendBleCommand(const IotCustomInfoParam& params, const DeviceInfo& deviceInfo,
        std::shared_ptr<BaseCallback> callback);
#endif
#ifdef IOTC_COAP_SUPPORT
    int32_t StartSendCoapCommand(const IotCustomInfoParam& params, const DeviceInfo& deviceInfo,
        std::shared_ptr<BaseCallback> callback);
#endif

    bool ValidateUdid(const std::string& udid);
    bool GetDeviceInfo(const std::string& udid, DeviceInfo& deviceInfo);
#ifdef IOTC_COAP_SUPPORT
    bool ValidateConfigureNetworkParam(const WifiConfigNetParam& params);
#endif
    bool ParseJsonToIotCustomInfoParam(const std::string& json, IotCustomInfoParam& params);
#ifdef IOTC_COAP_SUPPORT
    bool ParseJsonToWifiConfigNetParam(const std::string& json, WifiConfigNetParam& params);
#endif
    bool ParseCommandJsonToIotCustomInfoParam(const std::string& json, IotCustomInfoParam& params);
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_DEVICE_CONTROL_ADAPTER_H
