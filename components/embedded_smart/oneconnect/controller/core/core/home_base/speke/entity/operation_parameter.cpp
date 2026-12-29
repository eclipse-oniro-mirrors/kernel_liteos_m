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

#include "operation_parameter.h"
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {

OperationParameter::OperationParameter(const std::string& sessionId)
    : sessionId_(sessionId), selfType_(-1), peerType_(-1), callbackHandler_(nullptr),
      protocolVersion_(CommonConstants::PROTOCOL_VERSION_V1)
{
}

std::string OperationParameter::GetSessionId() const
{
    return sessionId_;
}

void OperationParameter::SetSessionId(const std::string& sessionId)
{
    sessionId_ = sessionId;
}

std::string OperationParameter::GetServiceType() const
{
    return serviceType_;
}

void OperationParameter::SetServiceType(const std::string& serviceType)
{
    serviceType_ = serviceType;
}

int32_t OperationParameter::GetSelfType() const
{
    return selfType_;
}

void OperationParameter::SetSelfType(int32_t selfType)
{
    selfType_ = selfType;
}

std::vector<uint8_t> OperationParameter::GetSelfId() const
{
    return selfId_;
}

void OperationParameter::SetSelfId(const std::vector<uint8_t>& selfId)
{
    selfId_ = selfId;
}

int32_t OperationParameter::GetPeerType() const
{
    return peerType_;
}

void OperationParameter::SetPeerType(int32_t peerType)
{
    peerType_ = peerType;
}

std::vector<uint8_t> OperationParameter::GetPeerId() const
{
    return peerId_;
}

void OperationParameter::SetPeerId(const std::vector<uint8_t>& peerId)
{
    peerId_ = peerId;
}

std::shared_ptr<HwDevAuthCallback> OperationParameter::GetCallbackHandler() const
{
    return callbackHandler_;
}

void OperationParameter::SetCallbackHandler(std::shared_ptr<HwDevAuthCallback> callbackHandler)
{
    callbackHandler_ = callbackHandler;
}

uint32_t OperationParameter::GetProtocolVersion() const
{
    return protocolVersion_;
}

void OperationParameter::SetProtocolVersion(uint32_t protocolVersion)
{
    protocolVersion_ = protocolVersion;
}

} // namespace IotcManagement
} // namespace OHOS