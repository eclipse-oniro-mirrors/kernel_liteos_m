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

#ifndef IDENTITY_INFO_H
#define IDENTITY_INFO_H

#include <string>
#include <vector>
#include <cstdint>
#include "identity_type.h"

namespace OHOS {
namespace IotcManagement {

class IdentityInfo {
public:
    IdentityInfo(const std::string& authId, IdentityType identityType);

    std::string GetAuthId() const;

    int32_t GetIdentityTypeValue() const;

    IdentityType GetIdentityType() const;

    void SetAuthId(const std::string& authId);

    void SetIdentityType(IdentityType identityType);

    void SetPhoneUuid(const std::string& phoneUuid);

    std::string GetPhoneUuid() const;

    static bool IsValid(IdentityInfo* identityInfo);

    std::vector<uint8_t> GetAuthIdBytes() const;

private:
    std::string authId_;
    std::string phoneUuid_;
    IdentityType identityType_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IDENTITY_INFO_H