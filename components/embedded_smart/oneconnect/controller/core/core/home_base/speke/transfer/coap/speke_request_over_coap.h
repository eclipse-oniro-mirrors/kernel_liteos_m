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

#ifndef SPECK_REQUEST_OVER_COAP_H
#define SPECK_REQUEST_OVER_COAP_H

#include <string>
#include "speke_request.h"

namespace OHOS {
namespace IotcManagement {

class SpekeRequestOverCoap : public SpekeRequest {
public:
    SpekeRequestOverCoap();
    ~SpekeRequestOverCoap() = default;

    SpekeRequestType GetType() const override { return SpekeRequestType::ADAPTER_COAP; }

    std::string GetIpAddress() const;
    void SetIpAddress(const std::string& ipAddress);

    int32_t GetPort() const;
    void SetPort(int32_t port);

    std::string GetUrl() const;
    void SetUrl(const std::string& url);

private:
    std::string mIpAddress_;
    int32_t mPort_;
    std::string mUrl_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SPECK_REQUEST_OVER_COAP_H
