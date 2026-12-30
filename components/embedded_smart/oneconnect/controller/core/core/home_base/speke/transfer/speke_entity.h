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

#ifndef SPEKE_ENTITY_H
#define SPEKE_ENTITY_H

#include <string>
#include <vector>
#include <cstdint>

namespace OHOS {
namespace IotcManagement {

class SpekeEntity {
public:
    SpekeEntity();
    ~SpekeEntity() = default;

    std::string GetDeviceId() const;
    void SetDeviceId(const std::string& deviceId);

    std::string GetDeviceName() const;
    void SetDeviceName(const std::string& deviceName);

    int32_t GetDeviceType() const;
    void SetDeviceType(int32_t deviceType);

    std::vector<uint8_t> GetDeviceUuid() const;
    void SetDeviceUuid(const std::vector<uint8_t>& uuid);

private:
    std::string deviceId_;
    std::string deviceName_;
    int32_t deviceType_;
    std::vector<uint8_t> deviceUuid_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SPEKE_ENTITY_H
