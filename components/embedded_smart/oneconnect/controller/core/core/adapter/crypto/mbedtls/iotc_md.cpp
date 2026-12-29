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

#include "iotc_md.h"
#include "iotc_constants.h"
#include "iotc_log.h"
namespace OHOS {
namespace IotcManagement {

IotcMd::IotcMd(IotcMdType type)
    : type_(type), ctx_(nullptr)
{
}

IotcMd::~IotcMd()
{
    Free();
}

mbedtls_md_type_t IotcMd::GetMbedtlsMdType(IotcMdType type)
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

bool IotcMd::IsMdLenValid(IotcMdType type, uint32_t len)
{
    if (type == IotcMdType::IOTC_MD_SHA256) {
        return len >= IOTC_MD_SHA256_BYTE_LEN;
    } else if (type == IotcMdType::IOTC_MD_SHA384) {
        return len >= IOTC_MD_SHA384_BYTE_LEN;
    } else if (type == IotcMdType::IOTC_MD_SHA512) {
        return len >= IOTC_MD_SHA512_BYTE_LEN;
    }
    IOTC_LOGW("invalid type %d", static_cast<int32_t>(type));
    return false;
}

int32_t IotcMd::Calc(IotcMdType type, const uint8_t* inData, uint32_t inLen, uint8_t* md, uint32_t mdLen)
{
    if (inData == nullptr || inLen == 0 || md == nullptr || !IsMdLenValid(type, mdLen)) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_md(mbedtls_md_info_from_type(GetMbedtlsMdType(type)), inData, inLen, md);
    if (ret != 0) {
        IOTC_LOGW("mbedtls md calc error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MD_CALC;
    }
    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMd::HmacCalc(const IotcHmacParam* param, uint8_t* hmac, uint32_t hmacLen)
{
    if ((param == nullptr) || (param->key == nullptr) || (param->keyLen == 0) ||
        (param->data == nullptr) || (param->dataLen == 0) || (hmac == nullptr) ||
        (!IsMdLenValid(param->md, hmacLen))) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_md_hmac(mbedtls_md_info_from_type(GetMbedtlsMdType(param->md)),
        param->key, param->keyLen, param->data, param->dataLen, hmac);
    if (ret != 0) {
        IOTC_LOGW("mbedtls hmac calc error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_HMAC_CALC;
    }
    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMd::Update(const uint8_t* inData, uint32_t inLen)
{
    if (ctx_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_md_update(static_cast<mbedtls_md_context_t*>(ctx_), inData, inLen);
    if (ret != 0) {
        IOTC_LOGW("mbedtls md update error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MD_UPDATE;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMd::Finish(uint8_t* outData, uint32_t outLen)
{
    if (ctx_ == nullptr || !IsMdLenValid(type_, outLen)) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_md_finish(static_cast<mbedtls_md_context_t*>(ctx_), outData);
    if (ret != 0) {
        IOTC_LOGW("mbedtls md calc error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MD_CALC;
    }
    return CommonConstants::COMMON_SUCCESS;
}

void IotcMd::Free()
{
    if (ctx_ != nullptr) {
        mbedtls_md_free(static_cast<mbedtls_md_context_t*>(ctx_));
        delete static_cast<mbedtls_md_context_t*>(ctx_);
        ctx_ = nullptr;
    }
}

} // namespace IotcManagement
} // namespace OHOS