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

#include "coap_oh_local_control_device_info_builder.h"

#include "iotc_log.h"
#include "local_coap_client.h"

namespace OHOS {
namespace IotcManagement {

CoapOhLocalControlDeviceInfoBuilder::CoapOhLocalControlDeviceInfoBuilder()
{
    server_ = CoapCommon::OH_LOCALCTRL_MCAST_ADDR;
    uri_ = CoapCommon::API_OH_LOCAL_CONTROL_INFO_URI;
    port_ = CoapCommon::LOCAL_CONTROL_PORT;
    std::string puuid = GetLocalCoapPuuid();
    if (puuid.empty()) {
        IOTC_LOGE("skip PUUID option because controller identity is unavailable");
        return;
    }
    options_ = {{ CoapOptionEnum::PUUID, puuid }};
}

CoapOhLocalControlDeviceInfoBuilder::~CoapOhLocalControlDeviceInfoBuilder()
{
}

} // namespace IotcManagement
} // namespace OHOS
