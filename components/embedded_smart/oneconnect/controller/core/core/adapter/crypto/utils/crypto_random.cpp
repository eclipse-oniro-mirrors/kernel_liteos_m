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

#include "crypto_random.h"
#include "iotc_log.h"
#include "iotc_constants.h"
#include "iotc_drbg.h"

namespace OHOS {
namespace IotcManagement {
CryptoRandom::CryptoRandom()
{
}

CryptoRandom::~CryptoRandom()
{
}

std::string CryptoRandom::RANDOM_CUSTOM_STR = "iotc_random";
const char* CryptoRandom::CHARS = "0123456789abcdefghijklmnopqrstuvwxyz";
const char* CryptoRandom::HEX_TABLE = "0123456789abcdef";

std::vector<uint8_t> CryptoRandom::GenerateRandom(uint32_t length)
{
    if (length == 0) {
        return {};
    }
    std::vector<uint8_t> output(length);
    if (output.empty()) {
        IOTC_LOGE("CryptoRandom::GenerateRandom length is 0");
        return output;
    }

    IotcDrbg drbg;
    int32_t ret = drbg.Init(RANDOM_CUSTOM_STR.c_str(), nullptr);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("CryptoRandom::GenerateRandom drbg init failed");
        output.clear();
        return output;
    }

    ret = drbg.Random(output.data(), length);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("CryptoRandom::GenerateRandom random failed");
        output.clear();
        return output;
    }

    return output;
}

std::string CryptoRandom::GenerateRandomHexString(uint32_t length)
{
    if (length == 0) {
        return "";
    }

    std::vector<uint8_t> randomBytes = GenerateRandom(length);
    if (randomBytes.empty()) {
        return "";
    }

    const size_t totalHexLen = randomBytes.size() * 2;
    std::string hexString;
    hexString.reserve(totalHexLen);

    for (uint8_t b : randomBytes) {
        // 高4位
        hexString += HEX_TABLE[(b >> 4) & 0x0F];
        // 低4位
        hexString += HEX_TABLE[b & 0x0F];
    }

    return hexString;
}

std::string CryptoRandom::GenerateRandomString(uint32_t length)
{   
    if (length == 0) {
        return "";
    }
    std::vector<uint8_t> randomBytes = GenerateRandom(length);
    if (randomBytes.empty()) {
        return "";
    }

    std::string result;
    for (size_t i = 0; i < randomBytes.size(); ++i) {
        result += CHARS[randomBytes[i] % 36];
    }
    return result;
}

} // namespace IotcManagement
} // namespace OHOS