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

#include "common_util.h"
#include "iotc_log.h"
#include <cstring>
#include <vector>
#include <initializer_list>

namespace OHOS {
namespace IotcManagement {

std::vector<uint8_t> CommonUtil::ConcatenateAll(const std::initializer_list<std::vector<uint8_t>>& byteArrays)
{
    if (byteArrays.size() == 0) {
        return {};
    }
    size_t totalLen = 0;
    for (const auto& arr : byteArrays) {
        if (totalLen > SIZE_MAX - arr.size()) {
            IOTC_LOGE("ConcatenateAll length overflow");
            return {};
        }
        totalLen += arr.size();
    }

    std::vector<uint8_t> mergedArray(totalLen);
    size_t offset = 0;
    for (const auto& arr : byteArrays) {
        if (arr.empty()) {
            continue;
        }
        std::memcpy(mergedArray.data() + offset, arr.data(), arr.size());
        offset += arr.size();
    }

    return mergedArray;
}

std::vector<uint8_t> CommonUtil::StringToBytes(const std::string& str)
{
    std::vector<uint8_t> result;
    result.reserve(str.length());
    for (size_t i = 0; i < str.length(); ++i) {
        result.push_back(static_cast<uint8_t>(str[i]));
    }
    return result;
}

std::string CommonUtil::Uint8ArrayToHexString(const std::vector<uint8_t>& bytes)
{
    if (bytes.empty()) {
        return "";
    }

    std::string hexChars(bytes.size() * CHARS_PER_BYTE, '\0');
    for (size_t index = 0; index < bytes.size(); ++index) {
        uint8_t value = bytes[index] & MAX_BYTE_VALUE;
        hexChars[index * CHARS_PER_BYTE] = HEX_ARRAY[value >> BITS_PER_CHAR];
        hexChars[index * CHARS_PER_BYTE + 1] = HEX_ARRAY[value & MAX_FOUR_BIT_VALUE];
    }
    return hexChars;
}

std::string CommonUtil::Uint8ArrayToString(const std::vector<uint8_t>& input)
{
    if (input.empty()) {
        return "";
    }

    std::string result(reinterpret_cast<const char*>(input.data()), input.size());
    return result;
}

std::vector<uint8_t> CommonUtil::StringToUint8Array(const std::string& str)
{
    if (str.empty()) {
        IOTC_LOGE("CommonUtil::StringToUint8Array str is empty");
        return {};
    }

    return std::vector<uint8_t>(str.begin(), str.end());
}

std::string CommonUtil::ToHexString(const std::vector<uint8_t>& bytes)
{
    if (bytes.empty()) {
        return "";
    }

    std::string hexChars(bytes.size() * CHARS_PER_BYTE, '\0');
    for (size_t index = 0; index < bytes.size(); ++index) {
        uint8_t value = bytes[index] & MAX_BYTE_VALUE;
        hexChars[index * CHARS_PER_BYTE] = HEX_ARRAY[value >> BITS_PER_CHAR];
        hexChars[index * CHARS_PER_BYTE + 1] = HEX_ARRAY[value & MAX_FOUR_BIT_VALUE];
    }
    return hexChars;
}

std::vector<uint8_t> CommonUtil::ToBytesFromHex(const std::string& inHex)
{
    if (inHex.empty()) {
        return {};
    }

    std::string hexStr = inHex;
    size_t length = hexStr.length();
    if ((length % CHARS_PER_BYTE) != 0) {
        hexStr = "0" + hexStr;
        length = length + 1;
    }

    std::vector<uint8_t> bytes(length / CHARS_PER_BYTE);
    for (size_t index = 0; index < length; index += CHARS_PER_BYTE) {
        int high = -1;
        int low = -1;

        char highChar = hexStr[index];
        char lowChar = hexStr[index + 1];

        if (highChar >= '0' && highChar <= '9') {
            high = highChar - '0';
        } else if (highChar >= 'a' && highChar <= 'f') {
            high = highChar - 'a' + 10;
        } else if (highChar >= 'A' && highChar <= 'F') {
            high = highChar - 'A' + 10;
        }

        if (lowChar >= '0' && lowChar <= '9') {
            low = lowChar - '0';
        } else if (lowChar >= 'a' && lowChar <= 'f') {
            low = lowChar - 'a' + 10;
        } else if (lowChar >= 'A' && lowChar <= 'F') {
            low = lowChar - 'A' + 10;
        }

        if (high == INVALID_CHAR || low == INVALID_CHAR) {
            IOTC_LOGE("CommonUtil::ToBytesFromHex invalid hex character");
            return std::vector<uint8_t>();
        }

        bytes[index / CHARS_PER_BYTE] = static_cast<uint8_t>((high << BITS_PER_CHAR) + low);
    }
    return bytes;
}

} // namespace IotcManagement
} // namespace OHOS