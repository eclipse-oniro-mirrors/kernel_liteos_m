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

#include "crypto_base64.h"
#include "iotc_base64.h"
#include "common_util.h"
#include "iotc_log.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

CryptoBase64::CryptoBase64()
{
}

CryptoBase64::~CryptoBase64()
{
}

std::string CryptoBase64::Encode(const std::vector<uint8_t>& data)
{
    if (data.empty()) {
        IOTC_LOGW("CryptoBase64::Encode data is empty");
        return "";
    }

    uint32_t outLen = 0;
    IotcBase64 base64;
    int32_t ret = base64.Encode(data.data(), data.size(), nullptr, &outLen);
    if (ret != CommonConstants::COMMON_SUCCESS || outLen == 0) {
        IOTC_LOGW("CryptoBase64::Encode get buffer size failed, ret=%{public}d", ret);
        return "";
    }

    std::vector<uint8_t> outData(outLen);
    ret = base64.Encode(data.data(), data.size(), outData.data(), &outLen);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGW("CryptoBase64::Encode encode failed, ret=%{public}d", ret);
        return "";
    }

    /* outLen 为实际文本长度(不含 mbedtls 追加的终止符),必须按 outLen 截取,
     * 否则末尾会多一个 '\0',被对端严格 base64 解码器判为非法字符而静默丢包 */
    return std::string(outData.begin(), outData.begin() + outLen);
}

std::string CryptoBase64::Encode(const std::string& data)
{
    if (data.empty()) {
        IOTC_LOGW("CryptoBase64::Encode data is empty");
        return "";
    }
    std::vector<uint8_t> bytes = CommonUtil::StringToUint8Array(data);
    return Encode(bytes);
}

std::vector<uint8_t> CryptoBase64::Decode(const std::string& data)
{
    if (data.empty()) {
        IOTC_LOGW("CryptoBase64::Decode data is empty");
        return {};
    }

    std::vector<uint8_t> input(data.begin(), data.end());
    uint32_t outLen = 0;
    IotcBase64 base64;
    int32_t ret = base64.Decode(input.data(), input.size(), nullptr, &outLen);
    if (ret != CommonConstants::COMMON_SUCCESS || outLen == 0) {
        IOTC_LOGW("CryptoBase64::Decode get buffer size failed, ret=%{public}d", ret);
        return {};
    }

    std::vector<uint8_t> output(outLen);
    ret = base64.Decode(input.data(), input.size(), output.data(), &outLen);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGW("CryptoBase64::Decode decode failed, ret=%{public}d", ret);
        return {};
    }

    return output;
}

std::vector<uint8_t> CryptoBase64::Decode(const std::vector<uint8_t>& data)
{
    if (data.empty()) {
        IOTC_LOGW("CryptoBase64::Decode data is empty");
        return {};
    }

    uint32_t outLen = 0;
    IotcBase64 base64;
    int32_t ret = base64.Decode(data.data(), data.size(), nullptr, &outLen);
    if (ret != CommonConstants::COMMON_SUCCESS || outLen == 0) {
        IOTC_LOGW("CryptoBase64::Decode get buffer size failed, ret=%{public}d", ret);
        return {};
    }

    std::vector<uint8_t> output(outLen);
    ret = base64.Decode(data.data(), data.size(), output.data(), &outLen);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGW("CryptoBase64::Decode decode failed, ret=%{public}d", ret);
        return {};
    }

    return output;
}

} // namespace IotcManagement
} // namespace OHOS
