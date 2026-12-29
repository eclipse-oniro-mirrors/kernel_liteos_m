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

#ifndef SPECK_TRANSFER_OVER_COAP_H
#define SPECK_TRANSFER_OVER_COAP_H

#include <string>
#include <memory>
#include "speke_request_over_coap.h"
#include "speke_transfer_layer.h"
#include "coap_device_api.h"
#include "inner_callback.h"
#include "base_entity_model.h"

namespace OHOS {
namespace IotcManagement {

class SpeckTransferOverCoap : public SpekeTransferLayer, public std::enable_shared_from_this<SpeckTransferOverCoap> {
public:
    SpeckTransferOverCoap(std::shared_ptr<SpekeRequestOverCoap> speckRequest);
    ~SpeckTransferOverCoap() = default;

    void Send(const std::string& sendData, std::shared_ptr<TransferResponseCallback> callback) override;

private:
    std::shared_ptr<SpekeRequestOverCoap> mSpeckRequestOverCoap_;
    std::shared_ptr<CoapDeviceApi> coapDeviceApi_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SPECK_TRANSFER_OVER_COAP_H
