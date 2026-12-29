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

#ifndef CRYPTO_BASE64_H
#define CRYPTO_BASE64_H

#include <vector>
#include <string>
#include <cstdint>

namespace OHOS {
namespace IotcManagement {

class CryptoBase64 {
public:
    CryptoBase64();
    ~CryptoBase64();

    static std::string Encode(const std::vector<uint8_t>& data);

    static std::string Encode(const std::string& data);

    static std::vector<uint8_t> Decode(const std::string& data);

    static std::vector<uint8_t> Decode(const std::vector<uint8_t>& data);
};

} // namespace IotcManagement
} // namespace OHOS

#endif // CRYPTO_BASE64_H
