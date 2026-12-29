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

#ifndef IOTC_AES_H
#define IOTC_AES_H

#include "crypto_mbedtls_common.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

class IotcAes {
public:
    IotcAes();
    ~IotcAes();

    int32_t GcmEncrypt(const IotcAesGcmParam* param, uint8_t* tag, uint32_t tagLen, uint8_t* buf);

    int32_t GcmDecrypt(const IotcAesGcmParam* param, const uint8_t* tag, uint32_t tagLen, uint8_t* buf);

    int32_t CbcEncrypt(const IotcAesCbcParam* param, uint8_t* buf, uint32_t* bufLen);

    int32_t CbcDecrypt(const IotcAesCbcParam* param, uint8_t* buf, uint32_t* bufLen);

private:
    int32_t CheckGcmParam(const IotcAesGcmParam* param);
    int32_t CheckCbcParam(const IotcAesCbcParam* param);
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_AES_H