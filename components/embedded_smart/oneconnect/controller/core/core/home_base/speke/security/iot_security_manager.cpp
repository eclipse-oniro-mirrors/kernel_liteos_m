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

#include "iot_security_manager.h"
#include "iotc_log.h"
#include "aes_gcm_util.h"
#include "crypto_random.h"
#include "common_util.h"

namespace OHOS {
namespace IotcManagement {

IotSecurityManager::IotSecurityManager(std::shared_ptr<CoapSessionEntity> entity, SecurityType type)
    : SecuritySessionManager(entity, type)
{
}

std::vector<uint8_t> IotSecurityManager::EncryptData(const std::vector<uint8_t>& byteContent)
{
    std::vector<uint8_t> result;
    if (mType_ != SecurityType::TYPE_GCM) {
        IOTC_LOGW("IotSecurityManager::EncryptData type is not GCM!");
        return result;
    }

    if (mPskKey_.empty()) {
        IOTC_LOGW("IotSecurityManager::EncryptData mPskKey is null!");
        return result;
    }

    if (byteContent.empty()) {
        IOTC_LOGW("IotSecurityManager::EncryptData byteContent is null");
        return result;
    }

    auto iv = CryptoRandom::GenerateRandom(mIvLenGcm_);
    if (iv.empty()) {
        IOTC_LOGW("IotSecurityManager::EncryptData generate random failed");
        return result;
    }

    auto encryptResult = AesGcmUtil::Encrypt(byteContent, mPskKey_, iv, {});
    if (encryptResult.empty()) {
        IOTC_LOGW("IotSecurityManager::EncryptData encrypt failed");
        return result;
    }

    result.resize(mIvLenGcm_ + encryptResult.size());
    for (size_t i = 0; i < mIvLenGcm_; ++i) {
        result[i] = iv[i];
    }
    for (size_t i = 0; i < encryptResult.size(); ++i) {
        result[mIvLenGcm_ + i] = encryptResult[i];
    }

    return result;
}

std::vector<uint8_t> IotSecurityManager::DecryptData(const std::vector<uint8_t>& data)
{
    std::vector<uint8_t> result;
    if (mType_ != SecurityType::TYPE_GCM) {
        IOTC_LOGW("IotSecurityManager::DecryptData type is not GCM!");
        return result;
    }

    if (data.size() < mIvLenGcm_) {
        IOTC_LOGW("IotSecurityManager::DecryptData data length error!");
        return result;
    }

    if (mPskKey_.empty()) {
        IOTC_LOGW("IotSecurityManager::DecryptData mPskKey is null!");
        return result;
    }

    std::vector<uint8_t> iv(data.begin(), data.begin() + mIvLenGcm_);
    std::vector<uint8_t> cipherAndTag(data.begin() + mIvLenGcm_, data.end());

    result = AesGcmUtil::Decrypt(cipherAndTag, mPskKey_, iv, {});
    if (result.empty()) {
        IOTC_LOGW("IotSecurityManager::DecryptData decrypt failed");
        return result;
    }

    return result;
}

void IotSecurityManager::Clear()
{
    IOTC_LOGI("IotSecurityManager::Clear in");
    mPskKey_.clear();
}

} // namespace IotcManagement
} // namespace OHOS