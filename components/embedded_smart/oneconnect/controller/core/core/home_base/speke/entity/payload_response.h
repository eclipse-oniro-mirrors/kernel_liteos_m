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

#ifndef PAYLOAD_RESPONSE_H
#define PAYLOAD_RESPONSE_H

#include <string>
#include <vector>
#include <cstdint>
#include "version_info.h"

namespace OHOS {
namespace IotcManagement {

class PayloadResponse {
public:
    PayloadResponse() = default;
    ~PayloadResponse() = default;
    static PayloadResponse FormJson(const std::string& payloadJson);
    VersionInfo GetVersion() const;
    std::string GetEpk() const;
    std::string GetChallenge() const;
    std::string GetKcfData() const;
    std::string GetSalt() const;
    int32_t GetErrorCode() const;
private:
    int32_t errorCode_;
    VersionInfo version_;
    std::string challenge_;
    std::string epk_;
    std::string kcfData_;
    std::string salt_;
    void ParseByJson(const std::string& payloadJson);
};

} // namespace IotcManagement
} // namespace OHOS

#endif // PAYLOAD_RESPONSE_H