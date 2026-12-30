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

#include "identity_info.h"
#include "iotc_log.h"
#include "iotc_md.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

IdentityInfo::IdentityInfo(const std::string& authId, IdentityType identityType)
    : authId_(authId), phoneUuid_(""), identityType_(identityType)
{
}

std::string IdentityInfo::GetAuthId() const
{
    return authId_;
}

IdentityType IdentityInfo::GetIdentityType() const
{
    return identityType_;
}

int32_t IdentityInfo::GetIdentityTypeValue() const
{
    if (identityType_ == IdentityType::UNKNOWN) {
        return IdentityType::UNKNOWN;
    }
    return identityType_;
}

void IdentityInfo::SetAuthId(const std::string& authId)
{
    authId_ = authId;
}

void IdentityInfo::SetIdentityType(IdentityType identityType)
{
    identityType_ = identityType;
}

void IdentityInfo::SetPhoneUuid(const std::string& phoneUuid)
{
    phoneUuid_ = phoneUuid;
}

std::string IdentityInfo::GetPhoneUuid() const
{
    return phoneUuid_;
}

bool IdentityInfo::IsValid(IdentityInfo* identityInfo)
{
    if (identityInfo == nullptr) {
        return false;
    }

    if (identityInfo->authId_.empty()) {
        return false;
    }
    return identityInfo->identityType_ != IdentityType::UNKNOWN;
}

std::vector<uint8_t> IdentityInfo::GetAuthIdBytes() const
{
    std::vector<uint8_t> result;
    if (authId_.empty()) {
        return result;
    }

    if (identityType_ == IdentityType::USER) {
        std::vector<uint8_t> hash(32);
        IotcMd md(IotcMdType::IOTC_MD_SHA256);
        int32_t ret = md.Calc(IotcMdType::IOTC_MD_SHA256,
            reinterpret_cast<const uint8_t*>(authId_.c_str()), authId_.size(), hash.data(), hash.size());
        if (ret == CommonConstants::COMMON_SUCCESS) {
            result = hash;
        }
    } else {
        result.assign(authId_.begin(), authId_.end());
    }
    return result;
}

} // namespace IotcManagement
} // namespace OHOS