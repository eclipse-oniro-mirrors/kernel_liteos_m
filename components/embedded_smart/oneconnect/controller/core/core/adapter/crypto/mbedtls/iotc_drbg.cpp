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

#include "iotc_drbg.h"
#include "iotc_constants.h"
#include "iotc_log.h"
#include <cstring>
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"

namespace OHOS {
namespace IotcManagement {

struct IotcDrbg::DrbgContext {
    IotcTrngCallback trng;
    void* ctrDrbg;
    void* entropy;

    DrbgContext() : trng(nullptr), ctrDrbg(nullptr), entropy(nullptr) {}
    ~DrbgContext()
    {
        if (ctrDrbg != nullptr) {
            mbedtls_ctr_drbg_free(static_cast<mbedtls_ctr_drbg_context*>(ctrDrbg));
            delete static_cast<mbedtls_ctr_drbg_context*>(ctrDrbg);
            ctrDrbg = nullptr;
        }
        if (entropy != nullptr) {
            mbedtls_entropy_free(static_cast<mbedtls_entropy_context*>(entropy));
            delete static_cast<mbedtls_entropy_context*>(entropy);
            entropy = nullptr;
        }
    }
};

IotcDrbg::IotcDrbg()
    : ctx_(nullptr)
{
}

IotcDrbg::~IotcDrbg()
{
    Deinit();
}

int32_t IotcDrbg::Init(const char* custom, IotcTrngCallback trng)
{
    if (ctx_ != nullptr) {
        Deinit();
    }

    ctx_ = new (std::nothrow) DrbgContext();
    if (ctx_ == nullptr) {
        IOTC_LOGW("malloc err");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    ctx_->trng = trng;
    ctx_->ctrDrbg = new (std::nothrow) mbedtls_ctr_drbg_context();
    ctx_->entropy = new (std::nothrow) mbedtls_entropy_context();

    if (ctx_->ctrDrbg == nullptr || ctx_->entropy == nullptr) {
        IOTC_LOGW("malloc err");
        delete ctx_;
        ctx_ = nullptr;
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    mbedtls_ctr_drbg_init(static_cast<mbedtls_ctr_drbg_context*>(ctx_->ctrDrbg));
    mbedtls_entropy_init(static_cast<mbedtls_entropy_context*>(ctx_->entropy));

    size_t customLen = (custom != nullptr) ? strlen(custom) : 0;
    int seedRet = mbedtls_ctr_drbg_seed(static_cast<mbedtls_ctr_drbg_context*>(ctx_->ctrDrbg),
        mbedtls_entropy_func, static_cast<mbedtls_entropy_context*>(ctx_->entropy),
        reinterpret_cast<const unsigned char*>(custom), customLen);
    if (seedRet != 0) {
        IOTC_LOGW("ctr_drbg seed failed [-0x%04x]", -seedRet);
        Deinit();
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_RANDOM;
    }

    return CommonConstants::COMMON_SUCCESS;
}

void IotcDrbg::Deinit()
{
    if (ctx_ != nullptr) {
        delete ctx_;
        ctx_ = nullptr;
    }
}

int32_t IotcDrbg::Random(uint8_t* out, uint32_t outLen)
{
    if ((ctx_ == nullptr) || (ctx_->ctrDrbg == nullptr) || (out == nullptr) || (outLen == 0)) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_ctr_drbg_random(static_cast<mbedtls_ctr_drbg_context*>(ctx_->ctrDrbg), out, outLen);
    if (ret != 0) {
        IOTC_LOGW("get mbedtls random error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_RANDOM;
    }

    return CommonConstants::COMMON_SUCCESS;
}

} // namespace IotcManagement
} // namespace OHOS