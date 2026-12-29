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

#include "speke_transfer_factory.h"
#ifdef IOTC_BLE_SUPPORT
#include "speke_transfer_over_adv_ble.h"
#include "speke_request_over_adv_ble.h"
#endif
#ifdef IOTC_COAP_SUPPORT
#include "speke_transfer_over_coap.h"
#endif
#include "speke_request.h"
#ifdef IOTC_COAP_SUPPORT
#include "speke_request_over_coap.h"
#endif
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {

std::shared_ptr<SpekeTransferLayer> SpekeTransferFactory::GetSpekeTransferLayer(
    std::shared_ptr<SpekeRequest> spekeRequest, std::shared_ptr<AdvBleRequest> request)
{
    if (!spekeRequest) {
        IOTC_LOGW("SpekeTransferFactory::GetSpekeTransferLayer spekeRequest is null");
        return nullptr;
    }

    auto reqType = spekeRequest->GetType();
    switch (reqType) {
        case SpekeRequestType::ADAPTER_BLE: {
#ifdef IOTC_BLE_SUPPORT
            auto bleReq = std::static_pointer_cast<SpekeRequestOverAdvBle>(spekeRequest);
            if (!bleReq || !request) {
                IOTC_LOGW("AdvBle request cast failed or request is null");
                return nullptr;
            }
            return std::make_shared<SpekeTransferOverAdvBle>(bleReq, request);
#else
            (void)request;
            IOTC_LOGW("BLE transport is disabled");
            return nullptr;
#endif
        }

#ifdef IOTC_COAP_SUPPORT
        case SpekeRequestType::ADAPTER_COAP: {
            auto coapReq = std::static_pointer_cast<SpekeRequestOverCoap>(spekeRequest);
            if (!coapReq) {
                IOTC_LOGW("Coap request cast failed");
                return nullptr;
            }
            return std::make_shared<SpeckTransferOverCoap>(coapReq);
        }
#endif
        default:
            IOTC_LOGW("unknown speke request type: %{public}d", static_cast<int>(reqType));
            break;
    }
    return nullptr;
}

} // namespace IotcManagement
} // namespace OHOS
