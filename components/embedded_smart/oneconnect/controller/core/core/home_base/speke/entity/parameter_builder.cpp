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

#include "parameter_builder.h"
#include "iotc_log.h"
#include "iotc_md.h"

namespace OHOS {
namespace IotcManagement {

ParameterBuilder::ParameterBuilder(const std::string& sessionId)
{
    parameter_ = new OperationParameter(sessionId);
    parameter_->SetServiceType(CommonConstants::SERVICE_TYPE);
}

ParameterBuilder* ParameterBuilder::SetPeerIdentityInfo(IdentityInfo* peerIdentityInfo)
{
    if (peerIdentityInfo == nullptr) {
        IOTC_LOGW("ParameterBuilder::SetPeerIdentityInfo peerIdentityInfo is null");
        return this;
    }

    std::vector<uint8_t> peerId = peerIdentityInfo->GetAuthIdBytes();
    parameter_->SetPeerId(peerId);
    parameter_->SetPeerType(peerIdentityInfo->GetIdentityTypeValue());
    return this;
}

ParameterBuilder* ParameterBuilder::SetCallbackMethods(std::shared_ptr<HwDevAuthCallback> callbackMethods)
{
    parameter_->SetCallbackHandler(callbackMethods);
    return this;
}

ParameterBuilder* ParameterBuilder::SetProtocolVersion(uint32_t protocolVersion)
{
    parameter_->SetProtocolVersion(protocolVersion);
    return this;
}

ParameterBuilder* ParameterBuilder::SetLocalIdentityInfo(std::shared_ptr<IdentityInfo> localIdentityInfo)
{
    if (localIdentityInfo == nullptr) {
        IOTC_LOGW("ParameterBuilder::SetLocalIdentityInfo localIdentityInfo is null");
        return this;
    }

    std::vector<uint8_t> selfId = localIdentityInfo->GetAuthIdBytes();
    parameter_->SetSelfId(selfId);
    parameter_->SetSelfType(localIdentityInfo->GetIdentityTypeValue());
    return this;
}

OperationParameter* ParameterBuilder::Build()
{
    return parameter_;
}

} // namespace IotcManagement
} // namespace OHOS