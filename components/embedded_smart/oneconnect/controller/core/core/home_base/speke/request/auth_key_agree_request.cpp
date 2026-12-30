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

#include "auth_key_agree_request.h"
#include "iotc_log.h"
#include "operation_code.h"
#include "speke_task.h"
#include "request_status.h"
#include "global_params.h"

namespace OHOS {
namespace IotcManagement {

AuthKeyAgreeRequest::AuthKeyAgreeRequest(std::shared_ptr<OperationParameter> operationParams, bool isClient,
    const ConfirmParams& confirmParams)
    : RequestBase(operationParams, GlobalParams::AKA_TIMEOUT)
{
    mRequestOperation_ = OperationCode::AUTH_KEY_AGREEMENT;
    mRequestStatus_ = std::make_shared<RequestStatus>(isClient);
    operationParams_ = operationParams;
    pin_ = confirmParams.GetPin();
    keyLength_ = confirmParams.GetKeyLength();
}

void AuthKeyAgreeRequest::Init()
{
    std::weak_ptr<RequestBase> weakThis = weak_from_this();
    auto wrapper = std::make_shared<TaskFeedbackImpl>();
    wrapper->onTaskHalted = [weakThis](int32_t operationResult) {
        auto self = weakThis.lock();
        if (!self) {
            IOTC_LOGW("onFailure: wrapper already destroyed");
            return;
        }
        self->OnTaskHalted(operationResult);
    };

    wrapper->onTaskFinished = [weakThis](int32_t operationResult, const std::vector<uint8_t>& returnData) {
        auto self = weakThis.lock();
        if (!self) {
            IOTC_LOGW("onFailure: wrapper already destroyed");
            return;
        }
        self->OnTaskFinished(operationResult, returnData);
    };

    wrapper->onDataTransmit = [weakThis](const std::string& sessionId, const std::vector<uint8_t>& data) {
        auto self = weakThis.lock();
        if (!self) {
            IOTC_LOGW("onFailure: wrapper already destroyed");
            return false;
        }
        return self->OnDataTransmit(sessionId, data);
    };

    pakeTask_ = std::make_shared<SpekeTask>(operationParams_, wrapper, mRequestStatus_->IsClient());
    pakeTask_->SetPin(pin_);
    pakeTask_->SetKeyLen(keyLength_);
    mTaskList_.push_back(pakeTask_.get());
    mCurrentTask_ = pakeTask_.get();
}

} // namespace IotcManagement
} // namespace OHOS
