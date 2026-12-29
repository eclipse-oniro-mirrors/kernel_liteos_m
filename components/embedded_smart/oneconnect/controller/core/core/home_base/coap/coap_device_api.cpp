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

#include "coap_device_api.h"
#include "coap_query_device_builder.h"
#include "iotc_log.h"
#include "coap_speke_builder.h"
#include "local_coap_client.h"
#include "coap_session_interface_builder.h"
#include "iot_coap_config_builder.h"
#include "iot_coap_control_builder.h"

#include <vector>

namespace OHOS {
namespace IotcManagement {
namespace {
std::string NormalizeResourcePath(const std::string& resource)
{
    if (resource.empty() || resource.front() == '/') {
        return resource;
    }
    return "/" + resource;
}

std::vector<std::pair<int32_t, std::string>> BuildSessionOptions(
    const std::shared_ptr<IotCoapSessionEntity>& session, int32_t seq)
{
    std::vector<std::pair<int32_t, std::string>> options;
    if (!session) {
        return options;
    }
    options.push_back({static_cast<int32_t>(CoapOptionEnum::SESSION_ID), session->GetSessionId()});
    options.push_back({static_cast<int32_t>(CoapOptionEnum::SEQUENCE_NUMBER), std::to_string(seq)});
    return options;
}
} // namespace

void CoapDeviceApi::SpekeHandshake(const std::string& ipAddress, const std::string& requestBody,
        const int32_t coapServerPortType, const std::string& url,
        std::shared_ptr<EntityResponseCallback> callback)
{
    if (!callback) {
        IOTC_LOGE("SpekeHandshake callback is null");
        return;
    }
    if (ipAddress.empty() || requestBody.empty()) {
        IOTC_LOGE("SpekeHandshake input invalid");
        return;
    }
    int32_t coapPort = CoapCommon::DEFAULT_COAP_PORT;
    if (coapServerPortType == CoapCommon::COAP_SERVER_PORT_HOME_CENTER_ROUTER_TYPE) {
        coapPort = CoapCommon::HOME_CENTER_COAP_PORT;
    } else if (coapServerPortType == CoapCommon::COAP_SERVER_PORT_LOCAL_CONTROL_TYPE) {
        coapPort = CoapCommon::LOCAL_CONTROL_PORT;
    }
    auto builder = std::make_shared<CoapSpekeBuilder>(ipAddress, coapPort, requestBody, url);
    CoapRequest(builder, callback);
}

void CoapDeviceApi::SendIotCreateSession(const std::string& ipAddress, const std::string& requestBody,
    const int32_t coapServerPortType, std::shared_ptr<EntityResponseCallback> callback)
{
    if (!callback) {
        IOTC_LOGE("SendIotCreateSession callback is null");
        return;
    }
    if (ipAddress.empty() || requestBody.empty()) {
        IOTC_LOGE("SendIotCreateSession input invalid");
        return;
    }
    int32_t coapPort = CoapCommon::DEFAULT_COAP_PORT;
    if (coapServerPortType == CoapCommon::COAP_SERVER_PORT_HOME_CENTER_ROUTER_TYPE) {
        coapPort = CoapCommon::HOME_CENTER_COAP_PORT;
    } else if (coapServerPortType == CoapCommon::COAP_SERVER_PORT_LOCAL_CONTROL_TYPE) {
        coapPort = CoapCommon::LOCAL_CONTROL_PORT;
    } else {
        IOTC_LOGW("other coapServerPortType");
    }
    auto builder = std::make_shared<CoapSessionInterfaceBuilder>(ipAddress, coapPort, requestBody);
    CoapRequest(builder, callback);
}

void CoapDeviceApi::SendCloudSetup(const std::string& ipAddress, const std::string& requestBody,
    std::shared_ptr<SpekeMessageCryptor> decoder, std::shared_ptr<EntityResponseCallback> callback)
{
    if (!callback) {
        IOTC_LOGE("SendCloudSetup callback is null");
        return;
    }
    if (ipAddress.empty() || requestBody.empty() || !decoder) {
        IOTC_LOGE("SendCloudSetup input invalid");
        return;
    }
    auto builder = std::make_shared<IotCoapConfigBuilder>(ipAddress, CoapCommon::DEFAULT_COAP_PORT, requestBody, decoder);
    CoapRequest(builder, callback);
}


void CoapDeviceApi::SendDeviceInfoQuery(const std::string& ipAddress,
    std::shared_ptr<EntityResponseCallback> callback)
{
    if (!callback) {
        IOTC_LOGE("SendDeviceInfoQuery callback is null");
        return;
    }
    if (ipAddress.empty()) {
        IOTC_LOGE("SendDeviceInfoQuery ipAddress is empty");
        return;
    }
    auto builder = std::make_shared<CoapQueryDeviceBuilder>(ipAddress);
    CoapRequest(builder, callback);
}

void CoapDeviceApi::CoapRequest(std::shared_ptr<CoapInfoBuilder> builder, std::shared_ptr<EntityResponseCallback> callback)
{
    if (!callback) {
        IOTC_LOGE("ScanOhCoapDevice callback is null");
        return;
    }
    auto localCoapClient = std::make_shared<LocalCoapClient>();
    if (!builder || !localCoapClient) {
        IOTC_LOGE("create CoapOhDeviceInfoBuilder or LocalCoapClient failed");
        return;
    }
    auto innerCallback = [callback](std::shared_ptr<BaseEntityModel> entity) {
        if (!entity) {
            IOTC_LOGW("CoapDeviceApi response entity is null");
            BaseEntityModel errEntity;
            errEntity.errorCode = -1;
            callback->OnResponse(&errEntity);
            return;
        }
        callback->OnResponse(entity.get());
    };
    if (builder->GetMethod() == CoapRequestMethod::GET) {
        localCoapClient->Get(builder, innerCallback);
    } else {
        localCoapClient->Post(builder, innerCallback);
    }
}

} // namespace IotcManagement
} // namespace OHOS
