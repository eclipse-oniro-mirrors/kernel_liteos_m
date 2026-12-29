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

#ifndef SECURITY_CIPHER_H
#define SECURITY_CIPHER_H

#include <vector>
#include <cstdint>

namespace OHOS {
namespace IotcManagement {

class SecurityCipher {
public:
    SecurityCipher(const std::vector<uint8_t>& sessionKey);
    ~SecurityCipher();

    void Destroy();

    std::vector<uint8_t> Encrypt(const std::vector<uint8_t>& data);

    std::vector<uint8_t> Decrypt(const std::vector<uint8_t>& data);

private:
    static constexpr uint8_t VERSION_ZERO = 0;
    static constexpr uint32_t VERSION_LENGTH = 1;
    static constexpr uint32_t IV_LENGTH = 12;
    static constexpr uint32_t TAG_LENGTH = 16;

    std::vector<uint8_t> sessionKey_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SECURITY_CIPHER_H