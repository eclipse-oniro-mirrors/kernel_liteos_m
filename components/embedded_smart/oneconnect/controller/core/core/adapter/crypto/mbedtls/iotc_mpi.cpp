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

#include "iotc_mpi.h"
#include "iotc_constants.h"
#include "iotc_log.h"
#include "mbedtls/bignum.h"
#include <new>

namespace OHOS {
namespace IotcManagement {

IotcMpi::IotcMpi()
    : mpi_(nullptr)
{
    mpi_ = new (std::nothrow) mbedtls_mpi();
    if (mpi_ != nullptr) {
        mbedtls_mpi_init(static_cast<mbedtls_mpi*>(mpi_));
    }
}

IotcMpi::~IotcMpi()
{
    Free();
}

void IotcMpi::Free()
{
    if (mpi_ != nullptr) {
        mbedtls_mpi_free(static_cast<mbedtls_mpi*>(mpi_));
        delete static_cast<mbedtls_mpi*>(mpi_);
        mpi_ = nullptr;
    }
}

int32_t IotcMpi::ImportBinary(const uint8_t* buf, uint32_t len)
{
    if (mpi_ == nullptr || buf == nullptr || len == 0) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_read_binary(static_cast<mbedtls_mpi*>(mpi_), buf, len);
    if (ret != 0) {
        IOTC_LOGW("import binary error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_IMPORT;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::ExportBinary(uint8_t* buf, uint32_t len)
{
    if (mpi_ == nullptr || buf == nullptr || len == 0) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_write_binary(static_cast<mbedtls_mpi*>(mpi_), buf, len);
    if (ret != 0) {
        IOTC_LOGW("export binary error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_EXPORT;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::Add(const IotcMpi* mpiA, const IotcMpi* mpiB)
{
    if (mpi_ == nullptr || mpiA == nullptr || mpiB == nullptr ||
        mpiA->mpi_ == nullptr || mpiB->mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_add_mpi(static_cast<mbedtls_mpi*>(mpi_),
        static_cast<mbedtls_mpi*>(mpiA->mpi_),
        static_cast<mbedtls_mpi*>(mpiB->mpi_));
    if (ret != 0) {
        IOTC_LOGW("add error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::Sub(const IotcMpi* mpiA, const IotcMpi* mpiB)
{
    if (mpi_ == nullptr || mpiA == nullptr || mpiB == nullptr ||
        mpiA->mpi_ == nullptr || mpiB->mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_sub_mpi(static_cast<mbedtls_mpi*>(mpi_),
        static_cast<mbedtls_mpi*>(mpiA->mpi_),
        static_cast<mbedtls_mpi*>(mpiB->mpi_));
    if (ret != 0) {
        IOTC_LOGW("sub error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::Mul(const IotcMpi* mpiA, const IotcMpi* mpiB)
{
    if (mpi_ == nullptr || mpiA == nullptr || mpiB == nullptr ||
        mpiA->mpi_ == nullptr || mpiB->mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_mul_mpi(static_cast<mbedtls_mpi*>(mpi_),
        static_cast<mbedtls_mpi*>(mpiA->mpi_),
        static_cast<mbedtls_mpi*>(mpiB->mpi_));
    if (ret != 0) {
        IOTC_LOGW("mul error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::Div(const IotcMpi* mpiA, const IotcMpi* mpiB, IotcMpi* mpiQ, IotcMpi* mpiR)
{
    if (mpi_ == nullptr || mpiA == nullptr || mpiB == nullptr ||
        mpiA->mpi_ == nullptr || mpiB->mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    mbedtls_mpi* q = (mpiQ != nullptr) ? static_cast<mbedtls_mpi*>(mpiQ->mpi_) : nullptr;
    mbedtls_mpi* r = (mpiR != nullptr) ? static_cast<mbedtls_mpi*>(mpiR->mpi_) : nullptr;

    int32_t ret = mbedtls_mpi_div_mpi(q, r,
        static_cast<mbedtls_mpi*>(mpiA->mpi_),
        static_cast<mbedtls_mpi*>(mpiB->mpi_));
    if (ret != 0) {
        IOTC_LOGW("div error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::Mod(const IotcMpi* mpiA, const IotcMpi* mpiB)
{
    if (mpi_ == nullptr || mpiA == nullptr || mpiB == nullptr ||
        mpiA->mpi_ == nullptr || mpiB->mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_mod_mpi(static_cast<mbedtls_mpi*>(mpi_),
        static_cast<mbedtls_mpi*>(mpiA->mpi_),
        static_cast<mbedtls_mpi*>(mpiB->mpi_));
    if (ret != 0) {
        IOTC_LOGW("mod error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::Exp(const IotcMpi* mpiA, const IotcMpi* mpiE, const IotcMpi* mpiN)
{
    if (mpi_ == nullptr || mpiA == nullptr || mpiE == nullptr || mpiN == nullptr ||
        mpiA->mpi_ == nullptr || mpiE->mpi_ == nullptr || mpiN->mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_exp_mod(static_cast<mbedtls_mpi*>(mpi_),
        static_cast<mbedtls_mpi*>(mpiA->mpi_),
        static_cast<mbedtls_mpi*>(mpiE->mpi_),
        static_cast<mbedtls_mpi*>(mpiN->mpi_),
        nullptr);
    if (ret != 0) {
        IOTC_LOGW("exp error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::Gcd(const IotcMpi* mpiA, const IotcMpi* mpiB)
{
    if (mpi_ == nullptr || mpiA == nullptr || mpiB == nullptr ||
        mpiA->mpi_ == nullptr || mpiB->mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_gcd(static_cast<mbedtls_mpi*>(mpi_),
        static_cast<mbedtls_mpi*>(mpiA->mpi_),
        static_cast<mbedtls_mpi*>(mpiB->mpi_));
    if (ret != 0) {
        IOTC_LOGW("gcd error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::InvMod(const IotcMpi* mpiA, const IotcMpi* mpiN)
{
    if (mpi_ == nullptr || mpiA == nullptr || mpiN == nullptr ||
        mpiA->mpi_ == nullptr || mpiN->mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_inv_mod(static_cast<mbedtls_mpi*>(mpi_),
        static_cast<mbedtls_mpi*>(mpiA->mpi_),
        static_cast<mbedtls_mpi*>(mpiN->mpi_));
    if (ret != 0) {
        IOTC_LOGW("inv_mod error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::Cmp(const IotcMpi* mpiA, const IotcMpi* mpiB) const
{
    if (mpi_ == nullptr || mpiA == nullptr || mpiB == nullptr ||
        mpiA->mpi_ == nullptr || mpiB->mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    return mbedtls_mpi_cmp_mpi(static_cast<mbedtls_mpi*>(mpiA->mpi_),
        static_cast<mbedtls_mpi*>(mpiB->mpi_));
}

int32_t IotcMpi::CmpInt(int32_t val) const
{
    if (mpi_ == nullptr) {
        IOTC_LOGW("invalid mpi");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    return mbedtls_mpi_cmp_int(static_cast<mbedtls_mpi*>(mpi_), val);
}

int32_t IotcMpi::ShiftLeft(const IotcMpi* mpiA, uint32_t count)
{
    if (mpi_ == nullptr || mpiA == nullptr || mpiA->mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_shift_l(static_cast<mbedtls_mpi*>(mpi_), count);
    if (ret != 0) {
        IOTC_LOGW("shift left error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::ShiftRight(const IotcMpi* mpiA, uint32_t count)
{
    if (mpi_ == nullptr || mpiA == nullptr || mpiA->mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_shift_r(static_cast<mbedtls_mpi*>(mpi_), count);
    if (ret != 0) {
        IOTC_LOGW("shift right error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::IsPrime(const IotcMpi* mpiA)
{
    if (mpiA == nullptr || mpiA->mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_is_prime_ext(static_cast<mbedtls_mpi*>(mpiA->mpi_), 40, nullptr, nullptr);
    if (ret == 0) {
        return 1;
    } else if (ret == MBEDTLS_ERR_MPI_NOT_ACCEPTABLE) {
        return 0;
    } else {
        IOTC_LOGW("is_prime error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }
}

int32_t IotcMpi::GenPrime(uint32_t bitLen)
{
    if (mpi_ == nullptr) {
        IOTC_LOGW("invalid mpi");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_gen_prime(static_cast<mbedtls_mpi*>(mpi_), bitLen, 0, nullptr, nullptr);
    if (ret != 0) {
        IOTC_LOGW("gen_prime error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::ReadString(int32_t radix, const char* s)
{
    if (mpi_ == nullptr || s == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_read_string(static_cast<mbedtls_mpi*>(mpi_), radix, s);
    if (ret != 0) {
        IOTC_LOGW("read_string error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::Lset(int32_t value)
{
    if (mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_lset(static_cast<mbedtls_mpi*>(mpi_), value);
    if (ret != 0) {
        IOTC_LOGW("lset error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::Copy(const IotcMpi& src)
{
    if (mpi_ == nullptr || src.mpi_ == nullptr) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret = mbedtls_mpi_copy(static_cast<mbedtls_mpi*>(mpi_),
        static_cast<const mbedtls_mpi*>(src.mpi_));
    if (ret != 0) {
        IOTC_LOGW("copy error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcMpi::WriteString(int32_t radix, char* s, size_t slen)
{
    if (mpi_ == nullptr || s == nullptr || slen == 0) {
        IOTC_LOGW("invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    size_t olen = 0;
    int32_t ret = mbedtls_mpi_write_string(static_cast<mbedtls_mpi*>(mpi_), radix, s, slen, &olen);
    if (ret != 0) {
        IOTC_LOGW("write_string error [-0x%04x]", -ret);
        return CommonConstants::IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION;
    }

    return CommonConstants::COMMON_SUCCESS;
}

} // namespace IotcManagement
} // namespace OHOS