/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#ifndef COAP_DEVICE_API_H
#define COAP_DEVICE_API_H

#include <string>
#include <memory>
#include "base_entity_model.h"
#include "inner_callback.h"
#include "base_builder.h"
#include "speke_message_cryptor.h"
#include "iot_coap_session_entity.h"

namespace OHOS {
namespace IotcManagement {

class CoapDeviceApi {
public:
    CoapDeviceApi() = default;
    ~CoapDeviceApi() = default;
    void SpekeHandshake(const std::string& ipAddress, const std::string& requestBody,
        const int32_t coapServerPortType, const std::string& url,
        std::shared_ptr<EntityResponseCallback> callback);
    void SendIotCreateSession(const std::string& ipAddress, const std::string& requestBody,
        const int32_t coapServerPortType, std::shared_ptr<EntityResponseCallback> callback);
    void SendCloudSetup(const std::string& ipAddress, const std::string& requestBody,
        std::shared_ptr<SpekeMessageCryptor> decoder, std::shared_ptr<EntityResponseCallback> callback);
    void SendDeviceInfoQuery(const std::string& ipAddress,
        std::shared_ptr<EntityResponseCallback> callback);
private:
    void CoapRequest(std::shared_ptr<CoapInfoBuilder> builder, std::shared_ptr<EntityResponseCallback> callback);
};

} // namespace IotcManagement
} // namespace OHOS

#endif // COAP_DEVICE_API_H
