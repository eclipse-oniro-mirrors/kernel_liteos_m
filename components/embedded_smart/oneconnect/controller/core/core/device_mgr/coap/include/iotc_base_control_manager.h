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

#ifndef IOTC_BASE_CONTROL_MANAGER_H
#define IOTC_BASE_CONTROL_MANAGER_H

#include <string>
#include <map>
#include <memory>
#include <mutex>
#include "coap_server.h"
#include "iotc_management.h"
#include "iotc_management_callback.h"
#include "iotc_management_device.h"
#include "device_connect_entity.h"
#include "session_structure.h"
#include "base_builder.h"
#include "coap_device_api.h"

namespace OHOS {
namespace IotcManagement {

class IotBaseControlManager {
public:
    virtual ~IotBaseControlManager() = default;

    virtual bool IsConnectedDevice(const DeviceInfo& deviceInfo) = 0;

    virtual int32_t ConnectDevice(const IotCustomInfoParam& params, const DeviceInfo& deviceInfo,
        std::shared_ptr<BaseCallback> callback);

    int32_t SendIotCoapCommand(const DeviceInfo& device, const IotCustomInfoParam& params, std::shared_ptr<BaseCallback> callback);

    int32_t SubscribeCoapEvent(const DeviceInfo& device, std::shared_ptr<BaseCallback> callback);

    int32_t UnsubscribeCoapEvent();

    int32_t SubscribeConnectStateEvent(const DeviceInfo& device, std::shared_ptr<BaseCallback> callback);

    int32_t UnsubscribeConnectStateEvent();


    void AddSessionStructure(const std::string& udid, std::shared_ptr<SessionStructure> structure);

    void ReleaseConnect(const DeviceInfo& device);

    void CleanTempData();

protected:
    virtual int32_t ConnectDeviceByAuth(const DeviceInfo& deviceInfo, const IotAuthEntity& authInfo,
        std::shared_ptr<BaseCallback> callback) = 0;
    virtual int32_t ConnectDeviceByPinCode(const DeviceInfo& deviceInfo, const std::string& udid, const std::string& pinCode,
        std::shared_ptr<BaseCallback> callback) = 0;
    
    virtual std::shared_ptr<CoapInfoBuilder> GetCommandBuilder(const DeviceInfo& device, const IotCustomInfoParam& params) = 0;

    virtual void CleanDeviceData(const DeviceInfo& device) = 0;

    virtual void InvalidateSession(const DeviceInfo& device);

    IotBaseControlManager();

    void RemoveSession(const std::string& udid);

    std::shared_ptr<SessionStructure> GetSessionStructure(const std::string& udid);

    std::string HandleCoapEventReport(const std::string& udid, const std::string& payload);
    std::string FindEventUdidByIp(const std::string& srcIp) const;

    std::map<std::string, std::shared_ptr<SessionStructure>> sessionMap_ = {};
    std::map<std::string, std::string> eventDeviceIpMap_ = {};
    std::map<std::string, std::shared_ptr<BaseCallback>> eventCallbackMap_ = {};
    std::unique_ptr<CoapServer> coapServer_;
    std::string coapServerBindIp_;
    std::shared_ptr<BaseCallback> dataReportCallback_;
    std::shared_ptr<BaseCallback> connectStateCallback_;
    std::unique_ptr<CoapDeviceApi> coapApi_ = std::unique_ptr<CoapDeviceApi>(new CoapDeviceApi());

    mutable std::mutex sessionMapMutex_;
    mutable std::mutex eventMutex_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_BASE_CONTROL_MANAGER_H
