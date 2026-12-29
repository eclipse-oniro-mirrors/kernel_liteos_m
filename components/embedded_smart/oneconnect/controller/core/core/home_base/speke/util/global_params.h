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

#ifndef GLOBAL_PARAMS_H
#define GLOBAL_PARAMS_H

#include <cstdint>

namespace OHOS {
namespace IotcManagement {

class GlobalParams {
public:
    static constexpr uint32_t SPEKE_CHALLENGE_LENGTH = 16;
    static constexpr uint32_t SPEKE_SECRET_LENGTH = 32;
    static constexpr uint32_t SPEKE_SECRET_LENGTH_256_MOD = 28;
    static constexpr uint32_t SPEKE_PUBLIC_LENGTH_256_MOD = 256;
    static constexpr uint32_t SPEKE_PUBLIC_LENGTH_384_MOD = 384;
    /**
     * EC SPEKE 协商使用 X25519。 secret 派生后扩展为 96B 后再做 hash2point。
     */
    static constexpr uint32_t PAKE_SECRET_LENGTH_EC = 96;
    static constexpr uint32_t PAKE_PUBLIC_BYTE_LEN_EC = 32;
    static constexpr uint32_t PAKE_PBKDF2_DEFAULT_ITER = 10000;
    static constexpr uint32_t SESSION_KEY_LENGTH = 16;
    static constexpr uint32_t HKDF_SALT_LENGTH = 16;
    static constexpr uint32_t HMAC_BLOCK_SIZE = 32;
    static constexpr uint32_t AKA_TIMEOUT = 15000;
    static constexpr uint32_t BIND_TIMEOUT = 15000;
    static constexpr uint32_t MAX_KEY_LEN = 1024;
    static constexpr uint32_t MPI_RADIX = 16;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // GLOBAL_PARAMS_H