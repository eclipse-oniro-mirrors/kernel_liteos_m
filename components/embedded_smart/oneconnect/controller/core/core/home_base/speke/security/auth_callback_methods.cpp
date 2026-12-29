/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "auth_callback_methods.h"
#include "iotc_log.h"
#include "iotc_constants.h"
#include "global_params.h"
#include "operation_code.h"
#include "confirm_params.h"
#include "security_adapter.h"
#include "security_cipher.h"
#include "speke_negotiate_callback.h"
#include "common_util.h"
#include "pass_through_data.h"

namespace OHOS {
namespace IotcManagement {

AuthCallbackMethods::AuthCallbackMethods(std::shared_ptr<SpekeNegotiateCallback> callback,
    uint32_t protocolVersion)
    : callback_(callback), protocolVersion_(protocolVersion)
{
}

void AuthCallbackMethods::OnOperationFinished(const std::string& sessionId, int32_t operationCode,
    int32_t result, const std::vector<uint8_t>& returnData)
{
    if (!callback_) {
        IOTC_LOGW("AuthCallbackMethods::OnOperationFinished callback is null");
        return;
    }
    if (sessionId.empty()) {
        IOTC_LOGE("AuthCallbackMethods::OnOperationFinished failed, sessionId is null");
        callback_->OnFailure(ReturnCode::INVALID_PARAMETERS, "sessionId is empty");
        return;
    }

    if (result != ReturnCode::SUCCESS) {
        IOTC_LOGE("AuthCallbackMethods::OnOperationFinished failed, result: %{public}d", result);
        callback_->OnFailure(result, "negotiate failed");
        return;
    }

    if (returnData.empty()) {
        IOTC_LOGE("AuthCallbackMethods::OnOperationFinished failed, returnData is invalid");
        callback_->OnFailure(ReturnCode::INVALID_PARAMETERS, "session key is invalid");
        return;
    }

    IOTC_LOGI("AuthCallbackMethods::OnOperationFinished success");
    auto cipher = std::make_shared<SecurityCipher>(returnData);
    callback_->OnSuccess(cipher);
}

bool AuthCallbackMethods::OnDataTransmit(const std::string& sessionId, const std::vector<uint8_t>& toPeerData)
{
    IOTC_LOGI("AuthCallbackMethods::OnDataTransmit");
    if (!callback_) {
        IOTC_LOGW("AuthCallbackMethods::OnDataTransmit callback is null");
        return false;
    }
    if (sessionId.empty()) {
        IOTC_LOGE("AuthCallbackMethods::OnDataTransmit failed, sessionId is null");
        callback_->OnFailure(ReturnCode::INVALID_PARAMETERS, "sessionId is empty");
        return false;
    }
    std::string peerDataStr = CommonUtil::Uint8ArrayToString(toPeerData);
    PassThroughData passThroughData(peerDataStr, sessionId, protocolVersion_);
    callback_->ToPeerData(passThroughData.ToJson(protocolVersion_));
    return true;
}

void AuthCallbackMethods::OnSessionKeyReturned(const std::string& sessionId, const std::vector<uint8_t>& sessionKey)
{
    IOTC_LOGI("AuthCallbackMethods::OnSessionKeyReturned");
}

ConfirmParams AuthCallbackMethods::OnReceiveRequest(const std::string& sessionId, int32_t operationCode)
{
    IOTC_LOGI("AuthCallbackMethods::OnReceiveRequest");
    ConfirmParams result;
    if (sessionId.empty()) {
        IOTC_LOGE("AuthCallbackMethods::OnReceiveRequest failed, sessionId is null");
        result.SetConfirmation(ReturnCode::REQUEST_REJECTED);
        return result;
    }
    result.SetConfirmation(IsAccept(operationCode) ? ReturnCode::REQUEST_ACCEPTED : ReturnCode::REQUEST_REJECTED);
    result.SetPin(SecurityAdapter::GetInstance().GetPinCode(sessionId));
    result.SetKeyLength(GlobalParams::SESSION_KEY_LENGTH);
    return result;
}

bool AuthCallbackMethods::IsAccept(int32_t operationCode) const
{
    if (operationCode != OperationCode::AUTH_KEY_AGREEMENT) {
        IOTC_LOGE("AuthCallbackMethods::IsAccept unsupported operation %{public}d", operationCode);
    }
    return operationCode == OperationCode::AUTH_KEY_AGREEMENT;
}

} // namespace IotcManagement
} // namespace OHOS
