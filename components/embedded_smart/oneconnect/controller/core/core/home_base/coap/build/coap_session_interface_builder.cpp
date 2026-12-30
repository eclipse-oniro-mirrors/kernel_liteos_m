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

#include "coap_session_interface_builder.h"

#include "iotc_coap_constant.h"
#include "iotc_log.h"
#include "local_coap_client.h"

namespace OHOS {
namespace IotcManagement {

CoapSessionInterfaceBuilder::CoapSessionInterfaceBuilder(
    const std::string& server, int32_t port, const std::string& request)
    : CoapRegisterBuilder(server, port, request)
{
    uri_ = CoapCommon::SESSION_INTERFACE_URL;
    defaultTimeout_ = CoapCommon::CREATE_COAP_SESSION_TIMEOUT;
    knownOptions_ = { CoapOptionEnum::SEQUENCE_NUMBER };
    std::string puuid = GetLocalCoapPuuid();
    if (puuid.empty()) {
        IOTC_LOGE("skip PUUID option because controller identity is unavailable");
        return;
    }
    options_ = {{ CoapOptionEnum::PUUID, puuid }};
}

} // namespace IotcManagement
} // namespace OHOS
