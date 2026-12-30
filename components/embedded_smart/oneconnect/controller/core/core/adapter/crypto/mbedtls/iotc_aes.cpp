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

#include "iotc_aes.h"
#include "iotc_constants.h"
#include "iotc_log.h"
#include "mbedtls/gcm.h"
#include "mbedtls/aes.h"
#include "mbedtls/cipher.h"
#include "mbedtls/ccm.h"

namespace OHOS {
namespace IotcManagement {

constexpr uint32_t BITS_PER_BYTES = 8;

IotcAes::IotcAes()
{
}

IotcAes::~IotcAes()
{
}

int32_t IotcAes::CheckGcmParam(const IotcAesGcmParam* param)
{
    if (param == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    if ((param->iv == nullptr) || (param->ivLen == 0)) {
        IOTC_LOGW("invalid iv %u", param->ivLen);
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    if ((param->key == nullptr) ||
        ((param->keyLen != IOTC_AES_128_KEY_BYTE_LEN) &&
        (param->keyLen != IOTC_AES_192_KEY_BYTE_LEN) &&
        (param->keyLen != IOTC_AES_256_KEY_BYTE_LEN))) {
        IOTC_LOGW("invalid key %u", param->keyLen);
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    if ((param->data == nullptr) || (param->dataLen == 0)) {
        IOTC_LOGW("invalid data");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    if ((param->addLen != 0) && (param->add == nullptr)) {
        IOTC_LOGW("invalid add");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcAes::CheckCbcParam(const IotcAesCbcParam* param)
{
    if (param == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    if (param->iv == nullptr) {
        IOTC_LOGW("invalid iv");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    if ((param->key == nullptr) ||
        ((param->keyLen != IOTC_AES_128_KEY_BYTE_LEN) &&
        (param->keyLen != IOTC_AES_192_KEY_BYTE_LEN) &&
        (param->keyLen != IOTC_AES_256_KEY_BYTE_LEN))) {
        IOTC_LOGW("invalid key %u", param->keyLen);
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    if ((param->data == nullptr) || (param->dataLen == 0) ||
        ((param->mode == IotcPaddingMode::ADAPTER_PADDING_NONE) && (param->dataLen % 16 != 0))) {
        IOTC_LOGW("invalid data %u", param->dataLen);
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcAes::GcmEncrypt(const IotcAesGcmParam* param, uint8_t* tag, uint32_t tagLen, uint8_t* buf)
{
    if (CheckGcmParam(param) != CommonConstants::COMMON_SUCCESS) {
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    mbedtls_gcm_context context;
    mbedtls_gcm_init(&context);

    int32_t ret = mbedtls_gcm_setkey(&context, MBEDTLS_CIPHER_ID_AES,
        param->key, param->keyLen * BITS_PER_BYTES);
    if (ret != 0) {
        IOTC_LOGW("set key err %d", ret);
        mbedtls_gcm_free(&context);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_AES_GCM_ENC;
    }

    ret = mbedtls_gcm_crypt_and_tag(&context, MBEDTLS_GCM_ENCRYPT, param->dataLen,
        param->iv, param->ivLen, param->add, param->addLen, param->data,
        buf, tagLen, tag);
    if (ret != 0) {
        IOTC_LOGW("encrypt err %d", ret);
    }

    mbedtls_gcm_free(&context);
    return ret == 0 ? CommonConstants::COMMON_SUCCESS : CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_AES_GCM_ENC;
}

int32_t IotcAes::GcmDecrypt(const IotcAesGcmParam* param, const uint8_t* tag, uint32_t tagLen, uint8_t* buf)
{
    if (CheckGcmParam(param) != CommonConstants::COMMON_SUCCESS) {
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    mbedtls_gcm_context context;
    mbedtls_gcm_init(&context);

    int32_t ret = mbedtls_gcm_setkey(&context, MBEDTLS_CIPHER_ID_AES,
        param->key, param->keyLen * BITS_PER_BYTES);
    if (ret != 0) {
        IOTC_LOGW("set key err %d", ret);
        mbedtls_gcm_free(&context);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_AES_GCM_DEC;
    }

    ret = mbedtls_gcm_auth_decrypt(&context, param->dataLen, param->iv, param->ivLen,
        param->add, param->addLen, tag, tagLen,
        param->data, buf);
    if (ret != 0) {
        IOTC_LOGW("decrypt err %d", ret);
    }

    mbedtls_gcm_free(&context);
    return ret == 0 ? CommonConstants::COMMON_SUCCESS : CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_AES_GCM_DEC;
}

mbedtls_cipher_padding_t GetPaddingMode(IotcPaddingMode mode)
{
    switch (mode) {
        case IotcPaddingMode::ADAPTER_PADDING_PKCS7:
            return MBEDTLS_PADDING_PKCS7;
        case IotcPaddingMode::ADAPTER_PADDING_ONE_AND_ZEROS:
            return MBEDTLS_PADDING_ONE_AND_ZEROS;
        case IotcPaddingMode::ADAPTER_PADDING_ZEROS_AND_LEN:
            return MBEDTLS_PADDING_ZEROS_AND_LEN;
        case IotcPaddingMode::ADAPTER_PADDING_ZEROS:
            return MBEDTLS_PADDING_ZEROS;
        default:
            return MBEDTLS_PADDING_NONE;
    }
}

mbedtls_cipher_type_t GetCipherType(uint32_t keyLen)
{
    switch (keyLen) {
        case IOTC_AES_128_KEY_BYTE_LEN:
            return MBEDTLS_CIPHER_AES_128_CBC;
        case IOTC_AES_192_KEY_BYTE_LEN:
            return MBEDTLS_CIPHER_AES_192_CBC;
        case IOTC_AES_256_KEY_BYTE_LEN:
            return MBEDTLS_CIPHER_AES_256_CBC;
        default:
            return MBEDTLS_CIPHER_NONE;
    }
}

int32_t IotcAes::CbcEncrypt(const IotcAesCbcParam* param, uint8_t* buf, uint32_t* bufLen)
{
    if (CheckCbcParam(param) != CommonConstants::COMMON_SUCCESS || buf == nullptr || bufLen == nullptr || *bufLen == 0) {
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    mbedtls_cipher_context_t ctx;
    mbedtls_cipher_init(&ctx);

    int32_t ret = mbedtls_cipher_setup(&ctx, mbedtls_cipher_info_from_type(GetCipherType(param->keyLen)));
    if (ret != 0) {
        IOTC_LOGW("cipher setup error [-0x%04x]", -ret);
        mbedtls_cipher_free(&ctx);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_AES_CBC_SETUP;
    }

    ret = mbedtls_cipher_setkey(&ctx, param->key, param->keyLen * BITS_PER_BYTES, MBEDTLS_ENCRYPT);
    if (ret != 0) {
        IOTC_LOGW("set key err [-0x%04x]", -ret);
        mbedtls_cipher_free(&ctx);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_AES_CBC_SETUP;
    }

    ret = mbedtls_cipher_set_padding_mode(&ctx, GetPaddingMode(param->mode));
    if (ret != 0) {
        IOTC_LOGW("set padding mode err [-0x%04x]", -ret);
        mbedtls_cipher_free(&ctx);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_AES_CBC_SETUP;
    }

    size_t outLen = *bufLen;
    ret = mbedtls_cipher_crypt(&ctx, param->iv, IOTC_AES_CBC_IV_LEN, param->data, param->dataLen, buf, &outLen);
    if (ret != 0) {
        IOTC_LOGW("crypt err [-0x%04x]", -ret);
        mbedtls_cipher_free(&ctx);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_AES_CBC_ENC;
    }
    *bufLen = outLen;

    mbedtls_cipher_free(&ctx);
    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcAes::CbcDecrypt(const IotcAesCbcParam* param, uint8_t* buf, uint32_t* bufLen)
{
    if (CheckCbcParam(param) != CommonConstants::COMMON_SUCCESS || buf == nullptr || bufLen == nullptr || *bufLen == 0) {
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    mbedtls_cipher_context_t ctx;
    mbedtls_cipher_init(&ctx);

    int32_t ret = mbedtls_cipher_setup(&ctx, mbedtls_cipher_info_from_type(GetCipherType(param->keyLen)));
    if (ret != 0) {
        IOTC_LOGW("cipher setup error [-0x%04x]", -ret);
        mbedtls_cipher_free(&ctx);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_AES_CBC_SETUP;
    }

    ret = mbedtls_cipher_setkey(&ctx, param->key, param->keyLen * BITS_PER_BYTES, MBEDTLS_DECRYPT);
    if (ret != 0) {
        IOTC_LOGW("set key err [-0x%04x]", -ret);
        mbedtls_cipher_free(&ctx);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_AES_CBC_SETUP;
    }

    ret = mbedtls_cipher_set_padding_mode(&ctx, GetPaddingMode(param->mode));
    if (ret != 0) {
        IOTC_LOGW("set padding mode err [-0x%04x]", -ret);
        mbedtls_cipher_free(&ctx);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_AES_CBC_SETUP;
    }

    size_t outLen = *bufLen;
    ret = mbedtls_cipher_crypt(&ctx, param->iv, IOTC_AES_CBC_IV_LEN, param->data, param->dataLen, buf, &outLen);
    if (ret != 0) {
        IOTC_LOGW("crypt err [-0x%04x]", -ret);
        mbedtls_cipher_free(&ctx);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_AES_CBC_DEC;
    }
    *bufLen = outLen;

    mbedtls_cipher_free(&ctx);
    return CommonConstants::COMMON_SUCCESS;
}

} // namespace IotcManagement
} // namespace OHOS