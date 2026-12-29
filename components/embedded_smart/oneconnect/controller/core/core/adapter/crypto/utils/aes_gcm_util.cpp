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

#include "aes_gcm_util.h"
#include "iotc_aes.h"
#include "crypto_mbedtls_common.h"
#include "iotc_constants.h"
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {

std::vector<uint8_t> AesGcmUtil::Encrypt(const std::vector<uint8_t>& plainData,
    const std::vector<uint8_t>& key, const std::vector<uint8_t>& iv,
    const std::vector<uint8_t>& aad)
{
    std::vector<uint8_t> result;
    if (plainData.empty() || key.empty() || iv.empty()) {
        IOTC_LOGW("AesGcmUtil::Encrypt input param null");
        return result;
    }

    std::vector<uint8_t> ciphertext(plainData.size());
    std::vector<uint8_t> tag(AUTH_TAG_LENGTH, 0);

    IotcAesGcmParam param = {};
    param.iv = iv.data();
    param.ivLen = iv.size();
    param.key = key.data();
    param.keyLen = key.size();
    param.add = aad.empty() ? nullptr : aad.data();
    param.addLen = aad.size();
    param.data = plainData.data();
    param.dataLen = plainData.size();

    IotcAes aes;
    int32_t ret = aes.GcmEncrypt(&param, tag.data(), tag.size(), ciphertext.data());
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGW("AesGcmUtil::Encrypt failed, ret=%{public}d", ret);
        return result;
    }

    result.insert(result.end(), ciphertext.begin(), ciphertext.end());
    result.insert(result.end(), tag.begin(), tag.end());

    return result;
}

std::vector<uint8_t> AesGcmUtil::Decrypt(const std::vector<uint8_t>& cipherData,
    const std::vector<uint8_t>& key, const std::vector<uint8_t>& iv,
    const std::vector<uint8_t>& aad)
{
    std::vector<uint8_t> result;
    if (cipherData.empty() || key.empty()) {
        IOTC_LOGW("AesGcmUtil::Decrypt input param null");
        return result;
    }

    if (cipherData.size() <= AUTH_TAG_LENGTH) {
        IOTC_LOGW("AesGcmUtil::Decrypt cipherData too short");
        return result;
    }

    size_t cipherLen = cipherData.size() - AUTH_TAG_LENGTH;
    std::vector<uint8_t> ciphertext(cipherData.begin(), cipherData.begin() + cipherLen);
    std::vector<uint8_t> tag(cipherData.begin() + cipherLen, cipherData.end());

    IotcAesGcmParam param = {};
    param.iv = iv.data();
    param.ivLen = iv.size();
    param.key = key.data();
    param.keyLen = key.size();
    param.add = aad.empty() ? nullptr : aad.data();
    param.addLen = aad.size();
    param.data = ciphertext.data();
    param.dataLen = ciphertext.size();

    result.resize(cipherLen, 0);
    IotcAes aes;
    int32_t ret = aes.GcmDecrypt(&param, tag.data(), tag.size(), result.data());
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGW("AesGcmUtil::Decrypt failed, ret=%{public}d", ret);
        result.clear();
        return result;
    }

    return result;
}

} // namespace IotcManagement
} // namespace OHOS