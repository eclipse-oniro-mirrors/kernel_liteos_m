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

#include "speke_transfer_over_coap.h"
#include "speke_entity.h"
#include "iotc_log.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

namespace {
constexpr int32_t COAP_NO_RESPONSE = -1;
}

SpeckTransferOverCoap::SpeckTransferOverCoap(std::shared_ptr<SpekeRequestOverCoap> speckRequest)
    : mSpeckRequestOverCoap_(speckRequest), coapDeviceApi_(std::make_shared<CoapDeviceApi>())
{
}

void SpeckTransferOverCoap::Send(const std::string& sendData, std::shared_ptr<TransferResponseCallback> callback)
{
    if (!callback) {
        IOTC_LOGW("SpeckTransferOverCoap::Send callback is null");
        return;
    }
    if (!mSpeckRequestOverCoap_ || mSpeckRequestOverCoap_->GetIpAddress().empty() || sendData.empty()) {
        IOTC_LOGW("SpeckTransferOverCoap::Send params are invalid");
        callback->OnFailure(CommonConstants::COMMON_PARAMETER_INVALID);
        return;
    }
    auto entityCallback = std::make_shared<EntityResponseCallbackImpl>();
    entityCallback->onResponse = [callback](BaseEntityModel* response) {
        if (response == nullptr) {
            IOTC_LOGW("EntityResponseCallbackImpl::OnResponse response is null");
            callback->OnFailure(CommonConstants::COMMON_FAILED);
            return;
        }
        if (response->errorCode != CommonConstants::COMMON_SUCCESS) {
            IOTC_LOGW("EntityResponseCallbackImpl::OnResponse failed, errorCode=%{public}d",
                response->errorCode);
            if (response->errorCode != COAP_NO_RESPONSE) {
                callback->OnFailure(response->errorCode);
            }
            return;
        }
        if (response->responseData.empty()) {
            IOTC_LOGW("EntityResponseCallbackImpl::OnResponse response data is empty");
            callback->OnFailure(CommonConstants::COMMON_FAILED);
            return;
        }
        callback->OnResponse(response->responseData);
    };

    coapDeviceApi_->SpekeHandshake(mSpeckRequestOverCoap_->GetIpAddress(),
        sendData, 1, mSpeckRequestOverCoap_->GetUrl(), entityCallback);
}

} // namespace IotcManagement
} // namespace OHOS
