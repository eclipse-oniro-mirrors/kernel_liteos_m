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

#include "coap_query_device_builder.h"

namespace OHOS {
namespace IotcManagement {

CoapQueryDeviceBuilder::CoapQueryDeviceBuilder(const std::string& server)
{
    server_ = server;
    port_ = CoapCommon::DEFAULT_COAP_PORT;
    uri_ = "/localSetup/deviceInfo";
    method_ = CoapRequestMethod::GET;
    defaultTimeout_ = 20;
}

} // namespace IotcManagement
} // namespace OHOS
