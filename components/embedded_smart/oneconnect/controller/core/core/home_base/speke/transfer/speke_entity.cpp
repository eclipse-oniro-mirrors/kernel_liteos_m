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

#include "speke_entity.h"

namespace OHOS {
namespace IotcManagement {

SpekeEntity::SpekeEntity() : deviceType_(0)
{
}

std::string SpekeEntity::GetDeviceId() const
{
    return deviceId_;
}

void SpekeEntity::SetDeviceId(const std::string& deviceId)
{
    deviceId_ = deviceId;
}

std::string SpekeEntity::GetDeviceName() const
{
    return deviceName_;
}

void SpekeEntity::SetDeviceName(const std::string& deviceName)
{
    deviceName_ = deviceName;
}

int32_t SpekeEntity::GetDeviceType() const
{
    return deviceType_;
}

void SpekeEntity::SetDeviceType(int32_t deviceType)
{
    deviceType_ = deviceType;
}

std::vector<uint8_t> SpekeEntity::GetDeviceUuid() const
{
    return deviceUuid_;
}

void SpekeEntity::SetDeviceUuid(const std::vector<uint8_t>& uuid)
{
    deviceUuid_ = uuid;
}

} // namespace IotcManagement
} // namespace OHOS
