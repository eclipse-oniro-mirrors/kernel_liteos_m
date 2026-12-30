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

#ifndef CRYPTO_SHA256_H
#define CRYPTO_SHA256_H

#include <vector>
#include <string>
#include <cstdint>

namespace OHOS {
namespace IotcManagement {

class CryptoSha256 {
public:
    CryptoSha256();
    ~CryptoSha256();

    static std::vector<uint8_t> CalcSha256(const std::vector<uint8_t>& data);

    static std::vector<uint8_t> CalcSha256(const std::string& data);

    static std::string CalcSha256HexString(const std::vector<uint8_t>& data);

    static std::string CalcSha256HexString(const std::string& data);

private:
    static std::string ToHexString(const std::vector<uint8_t>& data);
    static constexpr uint32_t SHA256_LEN = 32;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // CRYPTO_SHA256_H
