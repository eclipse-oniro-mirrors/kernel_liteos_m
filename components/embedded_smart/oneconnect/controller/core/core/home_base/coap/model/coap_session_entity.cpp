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

#include "coap_session_entity.h"
#include "iotc_json_object.h"
#include "common_util.h"
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {

std::string CoapSessionEntity::GetRandomNumberOne() const
{
    return randomNumberOne_;
}

void CoapSessionEntity::SetRandomNumberOne(const std::string& randomNumberOne)
{
    randomNumberOne_ = randomNumberOne;
}

std::string CoapSessionEntity::GetRandomNumberTwo() const
{
    return randomNumberTwo_;
}

void CoapSessionEntity::SetRandomNumberTwo(const std::string& randomNumberTwo)
{
    randomNumberTwo_ = randomNumberTwo;
}

std::string CoapSessionEntity::GetSessionId() const
{
    return sessionId_;
}

void CoapSessionEntity::SetSessionId(const std::string& sessionId)
{
    sessionId_ = sessionId;
}

int32_t CoapSessionEntity::GetSequence() const
{
    return sequence_;
}

void CoapSessionEntity::SetSequence(int32_t sequence)
{
    sequence_ = sequence;
}

int32_t CoapSessionEntity::GetDeviceSequence() const
{
    return deviceSequence_;
}

void CoapSessionEntity::SetDeviceSequence(int32_t deviceSequence)
{
    deviceSequence_ = deviceSequence;
}

std::string CoapSessionEntity::GetAuthCode() const
{
    return authCode_;
}

void CoapSessionEntity::SetAuthCode(const std::string& authCode)
{
    authCode_ = authCode;
}

std::vector<uint8_t> CoapSessionEntity::GetHichainSecret() const
{
    return hichainSecret_;
}

void CoapSessionEntity::SetHichainSecret(const std::vector<uint8_t>& hichainSecret)
{
    hichainSecret_ = hichainSecret;
}

int32_t CoapSessionEntity::GetDeviceVersion() const
{
    return deviceVersion_;
}

void CoapSessionEntity::SetDeviceVersion(int32_t deviceVersion)
{
    deviceVersion_ = deviceVersion;
}

bool CoapSessionEntity::Deserialize(const std::string& buf)
{
    if (buf.empty()) {
        IOTC_LOGE("buf is empty");
        return false;
    }

    IotcJsonObject* rootJson = IotcJsonObject::Parse(buf);
    if (rootJson == nullptr || rootJson->GetJsonObject() == nullptr) {
        IOTC_LOGE("parse json fail");
        return false;
    }

    SetRandomNumberOne(rootJson->GetString("randomNumberOne"));
    SetRandomNumberTwo(rootJson->GetString("randomNumberTwo"));
    SetSessionId(rootJson->GetString("sessionId"));
    SetSequence(rootJson->GetNumber("sequence", -1));
    SetDeviceSequence(rootJson->GetNumber("deviceSequence", -1));
    SetAuthCode(rootJson->GetString("authCode"));
    SetDeviceVersion(rootJson->GetNumber("deviceVersion", -1));

    std::string hichainSecretHex = rootJson->GetString("hichainSecret");
    if (!hichainSecretHex.empty()) {
        SetHichainSecret(CommonUtil::ToBytesFromHex(hichainSecretHex));
    }

    rootJson->DeleteJson();
    delete rootJson;
    return true;
}

} // namespace IotcManagement
} // namespace OHOS
