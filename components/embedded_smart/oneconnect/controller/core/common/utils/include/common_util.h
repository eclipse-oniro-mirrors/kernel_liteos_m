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

#ifndef COMMON_UTIL_H
#define COMMON_UTIL_H

#include <string>
#include <vector>
#include <cstdint>
#include <initializer_list>

namespace OHOS {
namespace IotcManagement {

class CommonUtil {
public:
    static std::vector<uint8_t> ConcatenateAll(const std::initializer_list<std::vector<uint8_t>>& byteArrays);

    static std::vector<uint8_t> StringToBytes(const std::string& str);

    static std::string Uint8ArrayToHexString(const std::vector<uint8_t>& bytes);

    static std::string Uint8ArrayToString(const std::vector<uint8_t>& input);

    static std::vector<uint8_t> StringToUint8Array(const std::string& str);

    static std::string ToHexString(const std::vector<uint8_t>& bytes);

    static std::vector<uint8_t> ToBytesFromHex(const std::string& inHex);

private:
    static constexpr const char* HEX_ARRAY = "0123456789abcdef";
    static constexpr int32_t HEXADECIMAL = 0x10;
    static constexpr int32_t INVALID_CHAR = -1;
    static constexpr int32_t CHARS_PER_BYTE = 2;
    static constexpr int32_t BITS_PER_CHAR = 4;
    static constexpr uint8_t MAX_BYTE_VALUE = 0xFF;
    static constexpr uint8_t MAX_FOUR_BIT_VALUE = 0x0F;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // COMMON_UTIL_H