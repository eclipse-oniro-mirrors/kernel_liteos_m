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

#include "security_cipher.h"
#include "iotc_log.h"
#include "crypto_random.h"
#include "aes_gcm_util.h"

namespace OHOS {
namespace IotcManagement {

SecurityCipher::SecurityCipher(const std::vector<uint8_t>& sessionKey)
    : sessionKey_(sessionKey)
{
}

SecurityCipher::~SecurityCipher()
{
    Destroy();
}

void SecurityCipher::Destroy()
{
    for (size_t i = 0; i < sessionKey_.size(); ++i) {
        sessionKey_[i] = 0;
    }
    sessionKey_.clear();
    sessionKey_.shrink_to_fit();
}

std::vector<uint8_t> SecurityCipher::Encrypt(const std::vector<uint8_t>& data)
{
    std::vector<uint8_t> output;
    if (sessionKey_.empty()) {
        IOTC_LOGW("SecurityCipher::Encrypt session key is null");
        return output;
    }

    if (data.empty()) {
        IOTC_LOGE("SecurityCipher::Encrypt data is null");
        return output;
    }

    std::vector<uint8_t> iv = CryptoRandom::GenerateRandom(IV_LENGTH);
    if (iv.empty()) {
        IOTC_LOGE("SecurityCipher::Encrypt random failed");
        return output;
    }

    auto encryptResult = AesGcmUtil::Encrypt(data, sessionKey_, iv, {});
    if (encryptResult.empty()) {
        IOTC_LOGE("SecurityCipher::Encrypt AesGcmUtil::Encrypt failed");
        return output;
    }

    output.resize(VERSION_LENGTH + IV_LENGTH + encryptResult.size());
    output[0] = VERSION_ZERO;
    for (size_t i = 0; i < IV_LENGTH; ++i) {
        output[VERSION_LENGTH + i] = iv[i];
    }
    for (size_t i = 0; i < encryptResult.size(); ++i) {
        output[VERSION_LENGTH + IV_LENGTH + i] = encryptResult[i];
    }

    return output;
}

std::vector<uint8_t> SecurityCipher::Decrypt(const std::vector<uint8_t>& data)
{
    std::vector<uint8_t> output;
    if (sessionKey_.empty()) {
        IOTC_LOGW("SecurityCipher::Decrypt session key is null");
        return output;
    }

    uint32_t minLength = VERSION_LENGTH + IV_LENGTH;
    if (data.empty() || data.size() <= minLength) {
        IOTC_LOGE("SecurityCipher::Decrypt data too short");
        return output;
    }

    uint8_t version = data[0];
    if (version != VERSION_ZERO) {
        IOTC_LOGE("SecurityCipher::Decrypt version not supported: %{public}d", version);
        return output;
    }

    std::vector<uint8_t> iv(data.begin() + VERSION_LENGTH, data.begin() + VERSION_LENGTH + IV_LENGTH);
    std::vector<uint8_t> cipherAndTag(data.begin() + VERSION_LENGTH + IV_LENGTH, data.end());

    output = AesGcmUtil::Decrypt(cipherAndTag, sessionKey_, iv, {});
    if (output.empty()) {
        IOTC_LOGE("SecurityCipher::Decrypt AesGcmUtil::Decrypt failed");
        return output;
    }

    return output;
}

} // namespace IotcManagement
} // namespace OHOS