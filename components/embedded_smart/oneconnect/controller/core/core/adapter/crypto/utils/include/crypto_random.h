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

#ifndef CRYPTO_RANDOM_H
#define CRYPTO_RANDOM_H

#include <vector>
#include <string>
#include <cstdint>

namespace OHOS {
namespace IotcManagement {

class CryptoRandom {
public:
    CryptoRandom();
    ~CryptoRandom();

    static std::vector<uint8_t> GenerateRandom(uint32_t length);

    static std::string GenerateRandomHexString(uint32_t length);

    static std::string GenerateRandomString(uint32_t length);

private:
    static std::string RANDOM_CUSTOM_STR;
    static const char* HEX_TABLE;
    static const char* CHARS;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // CRYPTO_RANDOM_H