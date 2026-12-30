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

#ifndef IOTC_KDF_H
#define IOTC_KDF_H

#include <cstdint>
#include "crypto_mbedtls_common.h"
#include "mbedtls/md.h"

namespace OHOS {
namespace IotcManagement {

class IotcKdf {
public:
    IotcKdf();
    ~IotcKdf();

    int32_t Pkcs5Pbkdf2Hmac(const IotcPbkdf2HmacParam* param, uint8_t* key, uint32_t keyLen);

    int32_t Hkdf(const IotcHkdfParam* param, uint8_t* key, uint32_t keyLen);

private:
    mbedtls_md_type_t GetMbedtlsMdType(IotcMdType type);
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_KDF_H