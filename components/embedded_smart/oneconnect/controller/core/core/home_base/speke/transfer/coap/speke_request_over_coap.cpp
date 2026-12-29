/*
 * Copyright (c) 2025-2025 Huawei Device Co., Ltd.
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

#include "speke_request_over_coap.h"

namespace OHOS {
namespace IotcManagement {

SpekeRequestOverCoap::SpekeRequestOverCoap()
    : SpekeRequest(), mIpAddress_(""), mPort_(-1), mUrl_("")
{
}

std::string SpekeRequestOverCoap::GetIpAddress() const
{
    return mIpAddress_;
}

void SpekeRequestOverCoap::SetIpAddress(const std::string& ipAddress)
{
    mIpAddress_ = ipAddress;
}

int32_t SpekeRequestOverCoap::GetPort() const
{
    return mPort_;
}

void SpekeRequestOverCoap::SetPort(int32_t port)
{
    mPort_ = port;
}

std::string SpekeRequestOverCoap::GetUrl() const
{
    return mUrl_;
}

void SpekeRequestOverCoap::SetUrl(const std::string& url)
{
    mUrl_ = url;
}

} // namespace IotcManagement
} // namespace OHOS