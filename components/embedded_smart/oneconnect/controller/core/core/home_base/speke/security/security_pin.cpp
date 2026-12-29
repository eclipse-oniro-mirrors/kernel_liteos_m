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

#include "security_pin.h"
#include "security_adapter.h"
#include "iotc_log.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

bool SecurityPin::Init(std::shared_ptr<IdentityInfo> localIdentityInfo,
    std::shared_ptr<MessageConfig> messageConfig)
{
    IOTC_LOGI("SecurityPin::Init");
    if (!localIdentityInfo || !IdentityInfo::IsValid(localIdentityInfo.get())) {
        IOTC_LOGE("SecurityPin::Init localIdentityInfo is invalid");
        return false;
    }
    if (messageConfig == nullptr) {
        IOTC_LOGE("SecurityPin::Init messageConfig is null");
        return false;
    }
    return SecurityAdapter::GetInstance().Init(localIdentityInfo, messageConfig);
}

std::string SecurityPin::NegotiateSpeke(const std::string& pinCode, const std::string& deviceId,
    int32_t spekeType, std::shared_ptr<SpekeNegotiateCallback> callback,
    uint32_t protocolVersion)
{
    IOTC_LOGI("SecurityPin::NegotiateSpeke spekeType=%{public}d ver=%{public}u", spekeType, protocolVersion);
    if (!callback) {
        IOTC_LOGE("SecurityPin::NegotiateSpeke callback is null");
        return "";
    }

    if (pinCode.empty()) {
        IOTC_LOGE("SecurityPin::NegotiateSpeke pinCode is empty");
        callback->OnFailure(ReturnCode::INVALID_PARAMETERS, "pinCode is empty");
        return "";
    }

    if (deviceId.empty()) {
        IOTC_LOGE("SecurityPin::NegotiateSpeke deviceId is empty");
        callback->OnFailure(ReturnCode::INVALID_PARAMETERS, "deviceId is empty");
        return "";
    }

    std::string sessionId;
    if (spekeType == SPEKE_TYPE_SECURITY) {
        IdentityInfo peerIdentityInfo(deviceId, IdentityType::DEVICE);
        sessionId = SecurityAdapter::GetInstance().ClientNegotiateSpeke(pinCode, &peerIdentityInfo,
            callback, protocolVersion);
    } else {
        IOTC_LOGE("SecurityPin::NegotiateSpeke spekeType is err: %{public}d", spekeType);
        return "";
    }

    IOTC_LOGI("SecurityPin::NegotiateSpeke sessionId=%{public}s", sessionId.c_str());
    return sessionId;
}

void SecurityPin::ReceivedMsg(const std::string& message, IdentityInfo* peerInfo, int32_t spekeType,
    uint32_t protocolVersion)
{
    IOTC_LOGI("SecurityPin::ReceivedMsg spekeType=%{public}d ver=%{public}u", spekeType, protocolVersion);
    if (message.empty()) {
        IOTC_LOGE("SecurityPin::ReceivedMsg message is empty");
        return;
    }
    if (!IdentityInfo::IsValid(peerInfo)) {
        IOTC_LOGE("SecurityPin::ReceivedMsg peerInfo is invalid");
        return;
    }
    if (spekeType == SPEKE_TYPE_SECURITY) {
        SecurityAdapter::GetInstance().ProcessReceivedMsg(message, peerInfo, protocolVersion);
    } else {
        IOTC_LOGE("SecurityPin::ReceivedMsg spekeType is err: %{public}d", spekeType);
    }
}

bool SecurityPin::CancelRequest(const std::string& sessionId, int32_t spekeType)
{
    IOTC_LOGI("SecurityPin::CancelRequest spekeType=%{public}d", spekeType);
    if (sessionId.empty()) {
        IOTC_LOGE("SecurityPin::CancelRequest sessionId is empty");
        return false;
    }
    if (spekeType == SPEKE_TYPE_SECURITY) {
        return SecurityAdapter::GetInstance().CancelRequest(sessionId);
    } 
    IOTC_LOGE("SecurityPin::CancelRequest spekeType is err: %{public}d", spekeType);
    return false;
}

void SecurityPin::CleanMemory()
{
    IOTC_LOGI("SecurityPin::CleanMemory");
    SecurityAdapter::GetInstance().Clear();
}

void SecurityPin::Destroy()
{
    IOTC_LOGI("SecurityPin::Destroy");
    SecurityAdapter::GetInstance().Destroy();
}

} // namespace IotcManagement
} // namespace OHOS