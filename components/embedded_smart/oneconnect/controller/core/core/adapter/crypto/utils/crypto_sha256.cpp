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

#include "crypto_sha256.h"
#include "iotc_log.h"
#include "iotc_constants.h"
#include "iotc_md.h"

namespace OHOS {
namespace IotcManagement {

CryptoSha256::CryptoSha256()
{
}

CryptoSha256::~CryptoSha256()
{
}

std::vector<uint8_t> CryptoSha256::CalcSha256(const std::vector<uint8_t>& data)
{
    if (data.empty()) {
        IOTC_LOGW("CryptoSha256::CalcSha256 invalid param");
        return {};
    }

    std::vector<uint8_t> hash(SHA256_LEN, 0);
    IotcMd md(IotcMdType::IOTC_MD_SHA256);
    int32_t result = md.Calc(IotcMdType::IOTC_MD_SHA256, data.data(), data.size(), hash.data(), hash.size());
    if (result != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("CryptoSha256::CalcSha256 failed, result=%{public}d", result);
        return {};
    }
    return hash;
}

std::vector<uint8_t> CryptoSha256::CalcSha256(const std::string& data)
{
    if (data.empty()) {
        IOTC_LOGW("CryptoSha256::CalcSha256 invalid param");
        return {};
    }

    std::vector<uint8_t> hash(SHA256_LEN, 0);
    IotcMd md(IotcMdType::IOTC_MD_SHA256);
    int32_t result = md.Calc(IotcMdType::IOTC_MD_SHA256,
        reinterpret_cast<const uint8_t*>(data.data()), data.size(), hash.data(), hash.size());
    if (result != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("CryptoSha256::CalcSha256 failed, result=%{public}d", result);
        return {};
    }
    return hash;
}

std::string CryptoSha256::CalcSha256HexString(const std::vector<uint8_t>& data)
{
    if (data.empty()) {
        IOTC_LOGW("CryptoSha256::CalcSha256HexString invalid param");
        return "";
    }

    std::vector<uint8_t> hash = CalcSha256(data);
    if (hash.empty()) {
        return "";
    }

    return ToHexString(hash);
}

std::string CryptoSha256::CalcSha256HexString(const std::string& data)
{
    if (data.empty()) {
        IOTC_LOGW("CryptoSha256::CalcSha256HexString invalid param");
        return "";
    }

    std::vector<uint8_t> hash = CalcSha256(data);
    if (hash.empty()) {
        return "";
    }

    return ToHexString(hash);
}

std::string CryptoSha256::ToHexString(const std::vector<uint8_t>& data)
{
    const char* hexTable = "0123456789ABCDEF";
    std::string hexString;
    hexString.reserve(data.size() * 2);

    for (uint8_t byte : data) {
        hexString += hexTable[(byte >> 4) & 0x0F];
        hexString += hexTable[byte & 0x0F];
    }
    return hexString;
}

} // namespace IotcManagement
} // namespace OHOS
