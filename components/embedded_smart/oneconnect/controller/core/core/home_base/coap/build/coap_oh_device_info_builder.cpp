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

#include "coap_oh_device_info_builder.h"

#include "iotc_log.h"
#include "local_coap_client.h"

namespace OHOS {
namespace IotcManagement {

CoapOhDeviceInfoBuilder::CoapOhDeviceInfoBuilder()
{
    server_ = CoapCommon::OH_CLOUDSETUP_MCAST_ADDR;
    uri_ = CoapCommon::API_OH_CLOUD_SETUP_INFO_URI;
    std::string puuid = GetLocalCoapPuuid();
    if (puuid.empty()) {
        IOTC_LOGE("skip PUUID option because controller identity is unavailable");
        return;
    }
    options_ = {{ CoapOptionEnum::PUUID, puuid }};
}

CoapOhDeviceInfoBuilder::~CoapOhDeviceInfoBuilder()
{
}

} // namespace IotcManagement
} // namespace OHOS
