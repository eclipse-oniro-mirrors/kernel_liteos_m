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

#include "e2e_security_api.h"
#include "iotc_log.h"
#include "iotc_constants.h"
#include "iotc_json_object.h"
#include "security_pin.h"
#include "identity_info.h"
#include "message_config.h"
#include "identity_type.h"
#include "security_adapter.h"
#include "security_cipher.h"
#include "crypto_random.h"

namespace OHOS {
namespace IotcManagement {

void E2eSecurityApi::InitSecuritySdk()
{
    IOTC_LOGI("E2eSecurityApi::InitSecuritySdk");
    std::string phoneAccountId = CryptoRandom::GenerateRandomHexString(8);
    Init(DEFAULT_SPEKE_USER_ID, phoneAccountId, SPEKE_REQUEST_RETRANSPORT_COUNT, SPEKE_REQUEST_RETRANSPORT_INTERVAL);
}

void E2eSecurityApi::Init(const std::string& userId, const std::string& phoneAccountId,
    uint32_t transportCount, uint32_t transportInterval)
{
    IOTC_LOGI("E2eSecurityApi::Init");
    if (userId.empty() || phoneAccountId.empty()) {
        IOTC_LOGE("E2eSecurityApi::Init userId or phoneAccountId is invalid");
        return;
    }

    auto identityInfo = std::make_shared<IdentityInfo>(userId, IdentityType::USER);
    identityInfo->SetPhoneUuid(phoneAccountId);

    auto messageConfig = std::make_shared<MessageConfig>();
    messageConfig->SetSpekeResendMaxCount(transportCount);
    messageConfig->SetSpekePeriod(transportInterval);

    SecurityPin::Init(identityInfo, messageConfig);
}

void E2eSecurityApi::Clear()
{
    IOTC_LOGI("E2eSecurityApi::Clear");
    SecurityPin::CleanMemory();
}

void E2eSecurityApi::Destroy()
{
    IOTC_LOGI("E2eSecurityApi::Destroy");
    SecurityPin::Destroy();
}

std::string E2eSecurityApi::StartNegotiateSpeke(const std::string& pinCode, const std::string& deviceId,
    std::shared_ptr<SpekeNegotiateCallback> negotiateCallback, int32_t spekeType,
    uint32_t protocolVersion)
{
    IOTC_LOGI("E2eSecurityApi::StartNegotiateSpeke spekeType=%{public}d ver=%{public}u",
        spekeType, protocolVersion);
    InitSecuritySdk();

    if (pinCode.empty() || deviceId.empty() || !negotiateCallback) {
        IOTC_LOGI("E2eSecurityApi::StartNegotiateSpeke params is invalid");
        return "";
    }

    std::string sessionId = SecurityPin::NegotiateSpeke(pinCode, deviceId, spekeType,
        negotiateCallback, protocolVersion);

    IOTC_LOGI("E2eSecurityApi::StartNegotiateSpeke sessionId=%{public}s", sessionId.c_str());
    return sessionId;
}

bool E2eSecurityApi::CancelNegotiateSpeke(const std::string& sessionId, int32_t spekeType)
{
    IOTC_LOGI("E2eSecurityApi::CancelNegotiateSpeke spekeType=%{public}d", spekeType);
    if (sessionId.empty()) {
        IOTC_LOGE("E2eSecurityApi::CancelNegotiateSpeke sessionId is invalid");
        return false;
    }

    return SecurityPin::CancelRequest(sessionId, spekeType);
}

void E2eSecurityApi::ProcessReceivedSpekeMsg(const std::string& deviceId, const std::string& response,
    int32_t spekeType, uint32_t protocolVersion)
{
    IOTC_LOGI("E2eSecurityApi::ProcessReceivedSpekeMsg spekeType=%{public}d ver=%{public}u",
        spekeType, protocolVersion);
    if (deviceId.empty() || response.empty()) {
        IOTC_LOGE("E2eSecurityApi::ProcessReceivedSpekeMsg params is invalid");
    }

    IdentityInfo identityInfo(deviceId, IdentityType::DEVICE);
    SecurityPin::ReceivedMsg(response, &identityInfo, spekeType, protocolVersion);
}

bool E2eSecurityApi::IsSupportHiChain(int32_t version)
{
    IOTC_LOGI("E2eSecurityApi::IsSupportHiChain version=%{public}d", version);
    return false;
}

void E2eSecurityApi::DestorySpeke(std::shared_ptr<SecurityCipher> securityCipher)
{
    IOTC_LOGI("E2eSecurityApi::DestorySpeke");
    if (!securityCipher) {
        return;
    }
    securityCipher->Destroy();
}

std::vector<uint8_t> E2eSecurityApi::EncryptData(std::shared_ptr<SecurityCipher> securityCipher, const std::vector<uint8_t>& data)
{
    if (data.empty() || !securityCipher) {
        IOTC_LOGE("E2eSecurityApi::EncryptData data or securityCipher is invalid");
        return {};
    }
    auto output = securityCipher->Encrypt(data);
    return output;
}

std::vector<uint8_t> E2eSecurityApi::DecryptData(std::shared_ptr<SecurityCipher> securityCipher, const std::vector<uint8_t>& data)
{
    if (data.empty() || !securityCipher) {
        IOTC_LOGE("E2eSecurityApi::DecryptData data or securityCipher is invalid");
        return {};
    }
    auto output = securityCipher->Decrypt(data);
    return output;
}

} // namespace IotcManagement
} // namespace OHOS