/*
 * Copyright (c) 2024-2024 Huawei Device Co., Ltd.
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

#ifndef CRYPTO_MBEDTLS_COMMON_H
#define CRYPTO_MBEDTLS_COMMON_H

#include <cstdint>
#include <cstddef>
#include <functional>

namespace OHOS {
namespace IotcManagement {

enum class IotcMdType : int32_t {
    IOTC_MD_NONE = 0,
    IOTC_MD_SHA256 = 1,
    IOTC_MD_SHA384 = 2,
    IOTC_MD_SHA512 = 3
};

enum class IotcPaddingMode : int32_t {
    ADAPTER_PADDING_NONE = 0,
    ADAPTER_PADDING_PKCS7 = 1,
    ADAPTER_PADDING_ONE_AND_ZEROS = 2,
    ADAPTER_PADDING_ZEROS_AND_LEN = 3,
    ADAPTER_PADDING_ZEROS = 4
};

enum class IotcEcdsaCurve : int32_t {
    IOTC_ECDSA_SECP256R1 = 0,
    IOTC_ECDSA_SECP256K1 = 1
};

enum class IotcEcdsaOpMode : int32_t {
    ADAPTER_ECDSA_OP_PUBLIC = 0,
    ADAPTER_ECDSA_OP_PRIVATE = 1
};

constexpr uint32_t IOTC_AES_128_KEY_BYTE_LEN = 16;
constexpr uint32_t IOTC_AES_192_KEY_BYTE_LEN = 24;
constexpr uint32_t IOTC_AES_256_KEY_BYTE_LEN = 32;
constexpr uint32_t IOTC_AES_CBC_IV_LEN = 16;
constexpr uint32_t IOTC_MD_SHA256_BYTE_LEN = 32;
constexpr uint32_t IOTC_MD_SHA384_BYTE_LEN = 48;
constexpr uint32_t IOTC_MD_SHA512_BYTE_LEN = 64;
constexpr uint32_t IOTC_X25519_KEY_LEN = 32;

struct IotcAesGcmParam {
    const uint8_t* iv;
    uint32_t ivLen;
    const uint8_t* key;
    uint32_t keyLen;
    const uint8_t* add;
    uint32_t addLen;
    const uint8_t* data;
    uint32_t dataLen;
};

struct IotcAesCbcParam {
    const uint8_t* iv;
    const uint8_t* key;
    uint32_t keyLen;
    const uint8_t* data;
    uint32_t dataLen;
    IotcPaddingMode mode;
};

struct IotcAesCcmParam {
    const uint8_t* iv;
    uint32_t ivLen;
    const uint8_t* key;
    uint32_t keyLen;
    const uint8_t* add;
    uint32_t addLen;
    const uint8_t* data;
    uint32_t dataLen;
};

struct IotcHmacParam {
    IotcMdType md;
    const uint8_t* key;
    uint32_t keyLen;
    const uint8_t* data;
    uint32_t dataLen;
};

struct IotcPbkdf2HmacParam {
    IotcMdType md;
    const uint8_t* password;
    uint32_t passwordLen;
    const uint8_t* salt;
    uint32_t saltLen;
    uint32_t iterCount;
};

struct IotcHkdfParam {
    IotcMdType md;
    const uint8_t* salt;
    uint32_t saltLen;
    const uint8_t* material;
    uint32_t materialLen;
    const uint8_t* info;
    uint32_t infoLen;
};

struct IotcEcdsaSignParam {
    IotcMdType md;
    const uint8_t* hash;
    uint32_t hashLen;
};

using IotcTrngCallback = std::function<int32_t(uint8_t*, uint32_t)>;

} // namespace IotcManagement
} // namespace OHOS

#endif // CRYPTO_MBEDTLS_COMMON_H
