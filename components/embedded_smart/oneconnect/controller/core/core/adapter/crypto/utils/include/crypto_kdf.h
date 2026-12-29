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

#ifndef CRYPTO_KDF_H
#define CRYPTO_KDF_H

#include <vector>
#include <cstdint>

namespace OHOS {
namespace IotcManagement {

class CryptoKdf {
public:
    CryptoKdf();
    ~CryptoKdf();

    static std::vector<uint8_t> HkdfSha256(const std::vector<uint8_t>& key,
        const std::vector<uint8_t>& salt, const std::vector<uint8_t>& info, uint32_t keyLen);

    static std::vector<uint8_t> HmacSha256(const std::vector<uint8_t>& key,
        const std::vector<uint8_t>& data);

    static std::vector<uint8_t> Pbkdf2HmacSha256(const std::vector<uint8_t>& password,
        const std::vector<uint8_t>& salt, uint32_t iterations, uint32_t dkLen);

private:
    static constexpr uint32_t HMAC_SHA256_LEN = 32;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // CRYPTO_KDF_H