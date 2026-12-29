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

#ifndef IOTC_MPI_H
#define IOTC_MPI_H

#include <cstdint>
#include <cstddef>

namespace OHOS {
namespace IotcManagement {

class IotcMpi {
public:
    IotcMpi();
    ~IotcMpi();

    void Free();

    IotcMpi(const IotcMpi&) = delete;
    IotcMpi& operator=(const IotcMpi&) = delete;
    IotcMpi(IotcMpi&&) = delete;
    IotcMpi& operator=(IotcMpi&&) = delete;

    int32_t Grow(uint32_t nBits);

    int32_t Lset(int32_t value);

    int32_t Copy(const IotcMpi& src);

    int32_t ReadString(int32_t radix, const char* s);

    int32_t WriteString(int32_t radix, char* s, size_t slen);

    int32_t ImportBinary(const uint8_t* buf, uint32_t len);

    int32_t ExportBinary(uint8_t* buf, uint32_t len);

    int32_t Add(const IotcMpi* mpiA, const IotcMpi* mpiB);

    int32_t Sub(const IotcMpi* mpiA, const IotcMpi* mpiB);

    int32_t Mul(const IotcMpi* mpiA, const IotcMpi* mpiB);

    int32_t Div(const IotcMpi* mpiA, const IotcMpi* mpiB, IotcMpi* mpiQ, IotcMpi* mpiR);

    int32_t Mod(const IotcMpi* mpiA, const IotcMpi* mpiB);

    int32_t Exp(const IotcMpi* mpiA, const IotcMpi* mpiE, const IotcMpi* mpiN);

    int32_t Gcd(const IotcMpi* mpiA, const IotcMpi* mpiB);

    int32_t InvMod(const IotcMpi* mpiA, const IotcMpi* mpiN);

    int32_t Cmp(const IotcMpi* mpiA, const IotcMpi* mpiB) const;

    int32_t CmpInt(int32_t val) const;

    int32_t ShiftLeft(const IotcMpi* mpiA, uint32_t count);

    int32_t ShiftRight(const IotcMpi* mpiA, uint32_t count);

    int32_t IsPrime(const IotcMpi* mpiA);

    int32_t GenPrime(uint32_t bitLen);

    void* GetMpi() const
    {
        return mpi_;
    }

private:
    void* mpi_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_MPI_H