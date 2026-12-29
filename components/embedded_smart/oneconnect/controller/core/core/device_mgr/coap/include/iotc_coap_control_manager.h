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

#ifndef IOTC_COAP_CONTROL_MANAGER_H
#define IOTC_COAP_CONTROL_MANAGER_H

#include <atomic>
#include <memory>
#include <string>
#include "iotc_base_control_manager.h"
#include "iotc_management_callback.h"
#include "iotc_management_device.h"
#include "iot_coap_session_entity.h"
#include "coap_session_interface_entity_model.h"
#include "coap_session_response_entity_model.h"
#include "coap_device_api.h"
#include "speke_negotiate_manager.h"
#include "speke_request_over_coap.h"

namespace OHOS {
namespace IotcManagement {

class IotCoapControlManager : public IotBaseControlManager {
public:
    static IotCoapControlManager& GetInstance();

    int32_t StartCoapConfigNet(const WifiConfigNetParam& params, const DeviceInfo& deviceInfo,
        std::shared_ptr<BaseCallback> callback);

    bool IsConnectedDevice(const DeviceInfo& deviceInfo) override;

protected:
    int32_t ConnectDeviceByAuth(const DeviceInfo& deviceInfo,
        const IotAuthEntity& authInfo, std::shared_ptr<BaseCallback> callback) override;
    int32_t ConnectDeviceByPinCode(const DeviceInfo& deviceInfo, const std::string& udid, const std::string& pinCode,
        std::shared_ptr<BaseCallback> callback) override;

    std::shared_ptr<CoapInfoBuilder> GetCommandBuilder(const DeviceInfo& device,
        const IotCustomInfoParam& params) override;

    void CleanDeviceData(const DeviceInfo& device) override;
    
    void InvalidateSession(const DeviceInfo& device) override;

private:
    IotCoapControlManager();
    ~IotCoapControlManager() = default;

    IotCoapControlManager(const IotCoapControlManager&) = delete;
    IotCoapControlManager& operator=(const IotCoapControlManager&) = delete;

    std::shared_ptr<IotCoapSessionEntity> GetCoapSession(const std::string& deviceID);
    void InitSessionStructure(const std::string& udid, std::shared_ptr<IotCoapSessionEntity> coapSession,
        std::shared_ptr<BaseCallback> callback);
    bool CheckAuth(const DeviceInfo& deviceInfo, const IotAuthEntity& authInfo);
    CoapSessionInterfaceEntityModel GetCreateSessionEntity();
    void HandleCreateSession(const DeviceInfo& deviceInfo, const std::string& sn1, BaseEntityModel* response,
        const IotAuthEntity& authInfo, std::shared_ptr<BaseCallback> callback);
    std::shared_ptr<IotCoapSessionEntity> BuildSessionEntity(const std::string& sn1, BaseEntityModel* response,
        const IotAuthEntity& authInfo);
    bool UpdateCoapSession(const std::string& deviceID, std::shared_ptr<IotCoapSessionEntity> session);

    void StartNegotiateSpeke(const std::string& udid, const std::string& ipAddress,
        const std::string& pinCode, std::shared_ptr<BaseCallback> callback);

    std::unique_ptr<SpekeNegotiateManager> spekeManager_;
    std::atomic<bool> isCoapConnecting_ = false;
    std::unique_ptr<CoapDeviceApi> coapApi_ = std::unique_ptr<CoapDeviceApi>(new CoapDeviceApi());
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_COAP_CONTROL_MANAGER_H
