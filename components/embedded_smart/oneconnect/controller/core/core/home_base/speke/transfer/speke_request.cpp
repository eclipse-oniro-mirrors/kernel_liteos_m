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

#include "speke_request.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

SpekeRequest::SpekeRequest() : protocolType_(0), protocolVersion_(CommonConstants::PROTOCOL_VERSION_V1)
{
}

int32_t SpekeRequest::GetStrategy() const
{
    return 0;
}

std::string SpekeRequest::GetDeviceId() const
{
    return deviceId_;
}

void SpekeRequest::SetDeviceId(const std::string& deviceId)
{
    deviceId_ = deviceId;
}

std::string SpekeRequest::GetPinCode() const
{
    return pinCode_;
}

void SpekeRequest::SetPinCode(const std::string& pinCode)
{
    pinCode_ = pinCode;
}

int32_t SpekeRequest::GetProtocolType() const
{
    return protocolType_;
}

void SpekeRequest::SetProtocolType(int32_t protocolType)
{
    protocolType_ = protocolType;
}

uint32_t SpekeRequest::GetProtocolVersion() const
{
    return protocolVersion_;
}

void SpekeRequest::SetProtocolVersion(uint32_t protocolVersion)
{
    protocolVersion_ = protocolVersion;
}

} // namespace IotcManagement
} // namespace OHOS
