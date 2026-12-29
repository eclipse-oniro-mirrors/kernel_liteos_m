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

#include "payload_response.h"
#include "iotc_json_object.h"
#include "iotc_constants.h"
#include <map>

namespace OHOS {
namespace IotcManagement {

PayloadResponse PayloadResponse::FormJson(const std::string& payloadJson) {
    PayloadResponse paylod;
    paylod.ParseByJson(payloadJson);
    return paylod;
}

void PayloadResponse::ParseByJson(const std::string& payloadJson) {
    if (payloadJson.empty()) {
        return;
    }
    IotcJsonObject* jsonObject = IotcJsonObject::Parse(payloadJson);
    if (jsonObject == nullptr || jsonObject->GetJsonObject() == nullptr) {
        if (jsonObject != nullptr) delete jsonObject;
        return;
    }
    IotcJsonObject* versionObj = jsonObject->GetObj(CommonConstants::KEY_VERSION);
    if (versionObj != nullptr && versionObj->GetJsonObject() != nullptr) {
        std::map<std::string, std::string> versionMap;
        versionMap[CommonConstants::KEY_CURRENT_VERSION] = versionObj->GetString(CommonConstants::KEY_CURRENT_VERSION);
        versionMap[CommonConstants::KEY_MIN_VERSION] = versionObj->GetString(CommonConstants::KEY_MIN_VERSION);
        versionMap[CommonConstants::KEY_SUPPORT_VERSION] = versionObj->GetString(CommonConstants::KEY_SUPPORT_VERSION);
        version_ = VersionInfo::ConstructorByJson(versionMap);
    }
    challenge_ = jsonObject->GetString(CommonConstants::FIELD_CHALLENGE);
    salt_ = jsonObject->GetString(CommonConstants::FIELD_SALT);
    epk_ = jsonObject->GetString(CommonConstants::FIELD_ED_PUBLIC);
    kcfData_ = jsonObject->GetString(CommonConstants::FIELD_CONFIG_DATA);
    errorCode_ = jsonObject->GetNumber(CommonConstants::KEY_ERROR_CODE, CommonConstants::COMMON_SUCCESS);
    jsonObject->DeleteJson();
    delete jsonObject;
}

VersionInfo PayloadResponse::GetVersion() const {
    return version_;
}

std::string PayloadResponse::GetEpk() const {
    return epk_;
}

std::string PayloadResponse::GetChallenge() const {
    return challenge_;
}

std::string PayloadResponse::GetKcfData() const {
    return kcfData_;
}

std::string PayloadResponse::GetSalt() const {
     return salt_;
}

int32_t PayloadResponse::GetErrorCode() const {
     return errorCode_;
}
} // namespace IotcManagement
} // namespace OHOS