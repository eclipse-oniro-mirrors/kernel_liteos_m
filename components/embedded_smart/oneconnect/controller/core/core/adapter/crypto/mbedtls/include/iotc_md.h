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

#ifndef IOTC_MD_H
#define IOTC_MD_H

#include <cstdint>
#include "crypto_mbedtls_common.h"
#include "mbedtls/md.h"

namespace OHOS {
namespace IotcManagement {

class IotcMd {
public:
    IotcMd(IotcMdType type);
    ~IotcMd();

    int32_t Calc(IotcMdType type, const uint8_t* inData, uint32_t inLen, uint8_t* md, uint32_t mdLen);

    int32_t HmacCalc(const IotcHmacParam* param, uint8_t* hmac, uint32_t hmacLen);

    int32_t Update(const uint8_t* inData, uint32_t inLen);

    int32_t Finish(uint8_t* outData, uint32_t outLen);

    void Free();

private:
    mbedtls_md_type_t GetMbedtlsMdType(IotcMdType type);
    bool IsMdLenValid(IotcMdType type, uint32_t len);

    IotcMdType type_;
    void* ctx_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_MD_H