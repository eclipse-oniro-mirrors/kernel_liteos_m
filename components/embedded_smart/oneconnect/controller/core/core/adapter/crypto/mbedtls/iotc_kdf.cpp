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

#include "iotc_kdf.h"
#include "iotc_constants.h"
#include "iotc_log.h"
#include "mbedtls/md.h"
#include "mbedtls/hkdf.h"
#include "mbedtls/pkcs5.h"

namespace OHOS {
namespace IotcManagement {

IotcKdf::IotcKdf()
{
}

IotcKdf::~IotcKdf()
{
}

mbedtls_md_type_t IotcKdf::GetMbedtlsMdType(IotcMdType type)
{
    switch (type) {
        case IotcMdType::IOTC_MD_NONE:
            return MBEDTLS_MD_NONE;
        case IotcMdType::IOTC_MD_SHA256:
            return MBEDTLS_MD_SHA256;
        case IotcMdType::IOTC_MD_SHA384:
            return MBEDTLS_MD_SHA384;
        case IotcMdType::IOTC_MD_SHA512:
            return MBEDTLS_MD_SHA512;
        default:
            IOTC_LOGW("invalid mode");
            return MBEDTLS_MD_NONE;
    }
}

int32_t IotcKdf::Pkcs5Pbkdf2Hmac(const IotcPbkdf2HmacParam* param, uint8_t* key, uint32_t keyLen)
{
    if ((param == nullptr) || (param->password == nullptr) || (param->passwordLen == 0) ||
        (param->salt == nullptr) || (param->saltLen == 0) || (key == nullptr) || (keyLen == 0)) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    mbedtls_md_context_t context;
    mbedtls_md_init(&context);

    int32_t ret = mbedtls_md_setup(&context, mbedtls_md_info_from_type(GetMbedtlsMdType(param->md)), 1);
    if (ret != 0) {
        IOTC_LOGW("md setup error [-0x%04x]", -ret);
        mbedtls_md_free(&context);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_PKCS5_PBKDF2_HMAC;
    }

    ret = mbedtls_pkcs5_pbkdf2_hmac(&context, param->password, param->passwordLen,
        param->salt, param->saltLen, param->iterCount, keyLen, key);
    if (ret != 0) {
        IOTC_LOGW("mbedtls_pkcs5_pbkdf2_hmac error [-0x%04x]", -ret);
    }

    mbedtls_md_free(&context);
    return ret == 0 ? CommonConstants::COMMON_SUCCESS : CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_PKCS5_PBKDF2_HMAC;
}

int32_t IotcKdf::Hkdf(const IotcHkdfParam* param, uint8_t* key, uint32_t keyLen)
{
    if ((param == nullptr) || (param->material == nullptr) || (key == nullptr) ||
        (param->materialLen == 0) || (keyLen == 0)) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_hkdf(mbedtls_md_info_from_type(GetMbedtlsMdType(param->md)),
        param->salt, param->saltLen,
        param->material, param->materialLen,
        param->info, param->infoLen,
        key, keyLen);
    if (ret != 0) {
        IOTC_LOGW("hkdf error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_HKDF;
    }

    return CommonConstants::COMMON_SUCCESS;
}

} // namespace IotcManagement
} // namespace OHOS