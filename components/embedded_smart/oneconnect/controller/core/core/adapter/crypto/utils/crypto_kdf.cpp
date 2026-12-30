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

#include "crypto_kdf.h"
#include "iotc_log.h"
#include "iotc_kdf.h"
#include "iotc_md.h"

namespace OHOS {
namespace IotcManagement {

CryptoKdf::CryptoKdf()
{
}

CryptoKdf::~CryptoKdf()
{
}

std::vector<uint8_t> CryptoKdf::HkdfSha256(const std::vector<uint8_t>& key,
    const std::vector<uint8_t>& salt, const std::vector<uint8_t>& info, uint32_t keyLen)
{
    // RFC 5869 permits an empty info field. The device local-control session
    // key derivation uses exactly that form (infoLen == 0).
    if (key.empty() || salt.empty() || keyLen == 0) {
        IOTC_LOGW("CryptoKdf::HkdfSha256 invalid param");
        return {};
    }

    IotcHkdfParam param = {};
    param.material = key.data();
    param.materialLen = key.size();
    param.salt = salt.data();
    param.saltLen = salt.size();
    param.info = info.empty() ? nullptr : info.data();
    param.infoLen = info.size();
    param.md = IotcMdType::IOTC_MD_SHA256;

    std::vector<uint8_t> outputKey(keyLen, 0);
    IotcKdf kdf;
    int32_t result = kdf.Hkdf(&param, outputKey.data(), keyLen);
    if (result != 0) {
        IOTC_LOGE("CryptoKdf::HkdfSha256 failed, result=%{public}d", result);
        return {};
    }
    return outputKey;
}

std::vector<uint8_t> CryptoKdf::HmacSha256(const std::vector<uint8_t>& key,
    const std::vector<uint8_t>& data)
{
    if (key.empty() || data.empty()) {
        IOTC_LOGW("CryptoKdf::HmacSha256 invalid param");
        return {};
    }

    IotcHmacParam param = {};
    param.md = IotcMdType::IOTC_MD_SHA256;
    param.key = key.data();
    param.keyLen = key.size();
    param.data = data.data();
    param.dataLen = data.size();

    std::vector<uint8_t> hmac(HMAC_SHA256_LEN, 0);
    IotcMd md(IotcMdType::IOTC_MD_SHA256);
    int32_t result = md.HmacCalc(&param, hmac.data(), hmac.size());
    if (result != 0) {
        IOTC_LOGE("CryptoKdf::HmacSha256 failed, result=%{public}d", result);
        return {};
    }
    return hmac;
}

std::vector<uint8_t> CryptoKdf::Pbkdf2HmacSha256(const std::vector<uint8_t>& password,
    const std::vector<uint8_t>& salt, uint32_t iterations, uint32_t dkLen)
{
    if (password.empty() || salt.empty() || iterations == 0 || dkLen == 0) {
        IOTC_LOGW("CryptoKdf::Pbkdf2HmacSha256 invalid param");
        return {};
    }

    IotcPbkdf2HmacParam param = {};
    param.md = IotcMdType::IOTC_MD_SHA256;
    param.password = password.data();
    param.passwordLen = password.size();
    param.salt = salt.data();
    param.saltLen = salt.size();
    param.iterCount = iterations;

    std::vector<uint8_t> out(dkLen, 0);
    int32_t result = IotcKdf().Pkcs5Pbkdf2Hmac(&param, out.data(), dkLen);
    if (result != 0) {
        IOTC_LOGE("CryptoKdf::Pbkdf2HmacSha256 failed, result=%{public}d", result);
        return {};
    }
    return out;
}

} // namespace IotcManagement
} // namespace OHOS
