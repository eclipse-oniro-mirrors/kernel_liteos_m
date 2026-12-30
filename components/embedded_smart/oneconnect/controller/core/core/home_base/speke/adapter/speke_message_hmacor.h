/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#ifndef SPEKE_MESSAGE_HMACOR_H
#define SPEKE_MESSAGE_HMACOR_H

#include <vector>
#include <cstdint>

namespace OHOS {
namespace IotcManagement {

class SpekeMessageHmacor {
public:
    virtual ~SpekeMessageHmacor() = default;

    virtual std::vector<uint8_t> Hmac(const std::vector<uint8_t>& data) = 0;

    virtual void Clear() = 0;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SPEKE_MESSAGE_HMACOR_H
