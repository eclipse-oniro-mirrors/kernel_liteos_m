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

#include "hw_device_auth_manager.h"
#include "iotc_log.h"
#include "request_manager.h"
#include "request_base.h"
#include "auth_key_agree_request.h"
#include "confirm_params.h"
#include "status_base.h"
#include "user_type.h"
#include "configured_version_info.h"
#include "speke_task_status.h"
#include "request_status.h"

namespace OHOS {
namespace IotcManagement {

std::mutex HwDeviceAuthManager::mutex_;
HwDeviceAuthManager* HwDeviceAuthManager::instance_ = nullptr;

HwDeviceAuthManager::HwDeviceAuthManager()
{
    ConfiguredVersionInfo::Init();
}

HwDeviceAuthManager::~HwDeviceAuthManager()
{
}

HwDeviceAuthManager& HwDeviceAuthManager::GetInstance()
{
    if (instance_ == nullptr) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (instance_ == nullptr) {
            instance_ = new HwDeviceAuthManager();
        }
    }
    return *instance_;
}

bool HwDeviceAuthManager::CheckParamsValidity(std::shared_ptr<OperationParameter> operationParams) const
{
    if (!operationParams || !operationParams->GetCallbackHandler() || operationParams->GetSessionId().empty()) {
        IOTC_LOGE("HwDeviceAuthManager: CallbackHandler or SessionId is null");
        return false;
    }

    if (operationParams->GetPeerId().size() > MAX_AUTH_ID_LEN ||
        operationParams->GetSelfId().size() > MAX_AUTH_ID_LEN) {
        IOTC_LOGE("HwDeviceAuthManager: authId is too long");
        return false;
    }

    if (operationParams->GetSessionId().empty() || operationParams->GetPeerId().empty() ||
        operationParams->GetSelfId().empty()) {
        IOTC_LOGE("HwDeviceAuthManager: sessionInfo is invalid");
        return false;
    }

    if (!UserType::ValidUserType(operationParams->GetPeerType()) ||
        !UserType::ValidUserType(operationParams->GetSelfType())) {
        IOTC_LOGE("HwDeviceAuthManager: invalid user type");
        return false;
    }

    return true;
}

int32_t HwDeviceAuthManager::GetSessionKeyWithPin(std::shared_ptr<OperationParameter> operationParams,
    const std::string& pinCode, int32_t keyLength)
{
    if (!operationParams) {
        IOTC_LOGE("HwDeviceAuthManager: operationParams is null");
        return ReturnCode::REQUEST_REJECTED;
    }

    if (pinCode.empty()) {
        IOTC_LOGE("HwDeviceAuthManager: pinCode is empty");
        return ReturnCode::INVALID_PARAMETERS;
    }

    std::string sessionId = operationParams->GetSessionId();
    if (sessionId.empty()) {
        IOTC_LOGE("HwDeviceAuthManager: sessionId is empty");
        return ReturnCode::INVALID_PARAMETERS;
    }

    if (RequestManager::GetInstance().GetRequest(sessionId) != nullptr) {
        IOTC_LOGE("HwDeviceAuthManager: conflict auth key agree request");
        return ReturnCode::CONFLICT_REQUEST;
    }
    ConfirmParams confirmParams;
    confirmParams.SetPin(pinCode);
    confirmParams.SetKeyLength(keyLength);

    auto authKeyAgreeRequest = std::make_shared<AuthKeyAgreeRequest>(operationParams, true, confirmParams);
    authKeyAgreeRequest->Init();
    int32_t ret = RequestManager::GetInstance().AddRequest(sessionId, authKeyAgreeRequest);
    if (ret == ReturnCode::REQUEST_ACCEPTED) {
        std::shared_ptr<RequestBase> request = RequestManager::GetInstance().GetRequest(sessionId);
        if (!request) {
            IOTC_LOGE("HwDeviceAuthManager: get auth key agree request failed");
            return ret;
        }
        request->DoStart();
    }
    return ret;
}

int32_t HwDeviceAuthManager::ProcessReceivedData(std::shared_ptr<OperationParameter> operationParams,
    const std::string& receivedData)
{
    if (!CheckParamsValidity(operationParams)) {
        return ReturnCode::INVALID_PARAMETERS;
    }
    std::string sessionId = operationParams->GetSessionId();
    std::shared_ptr<RequestBase> request = RequestManager::GetInstance().GetRequest(sessionId);
    bool isCanceled = request != nullptr && request->GetRequestStatus() != nullptr
        && (request->GetRequestStatus()->IsCanceled() || request->GetRequestStatus()->IsFinished());
    if (isCanceled) {
        IOTC_LOGE("HwDeviceAuthManager: request is canceled or finished");
        return ReturnCode::REQUEST_NOT_FOUND;
    }
    if (!request) {
        IOTC_LOGE("HwDeviceAuthManager: request not found for process received data");
        return ReturnCode::REQUEST_NOT_FOUND;
    }
    int32_t ret = request->ProcessReceivedData(receivedData);
    if (ret != ReturnCode::SUCCESS) {
        IOTC_LOGE("HwDeviceAuthManager::ProcessReceivedData task failed ret=%{public}d", ret);
    }
    return ret;
}

int32_t HwDeviceAuthManager::CancelRequest(const std::string& sessionId)
{
    if (sessionId.empty()) {
        IOTC_LOGE("HwDeviceAuthManager: invalid parameters when call cancel");
        return ReturnCode::INVALID_PARAMETERS;
    }

    std::shared_ptr<RequestBase> request = RequestManager::GetInstance().GetRequest(sessionId);
    if (!request) {
        return ReturnCode::REQUEST_NOT_FOUND;
    }
    bool isCanceled =  request->GetRequestStatus() != nullptr
        && (request->GetRequestStatus()->IsCanceled() || request->GetRequestStatus()->IsFinished());
    if (isCanceled) {
        return ReturnCode::SUCCESS;
    }

    request->DoCancel();
    return ReturnCode::SUCCESS;
}

} // namespace IotcManagement
} // namespace OHOS