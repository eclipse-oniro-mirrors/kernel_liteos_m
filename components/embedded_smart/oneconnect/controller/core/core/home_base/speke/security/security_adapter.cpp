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

#include "security_adapter.h"
#include "iotc_log.h"
#include "iotc_drbg.h"
#include "parameter_builder.h"
#include "pass_through_data.h"
#include "global_params.h"
#include "auth_callback_methods.h"
#include "hw_device_auth_manager.h"
#include "request_manager.h"
#include "crypto_random.h"

namespace OHOS {
namespace IotcManagement {

SecurityAdapter::SecurityAdapter()
    : isInit_(false), localIdentityInfo_(nullptr), messageConfig_(nullptr)
{
}

SecurityAdapter& SecurityAdapter::GetInstance()
{
    static SecurityAdapter instance;
    return instance;
}

std::string SecurityAdapter::GenerateSessionId()
{
    return CryptoRandom::GenerateRandomHexString(SESSION_ID_SIZE);
}

std::string SecurityAdapter::GetPinCode(const std::string& sessionId)
{
    auto it = pinCodeMap_.find(sessionId);
    if (it == pinCodeMap_.end()) {
        IOTC_LOGW("SecurityAdapter::GetPinCode is undefined");
        return "";
    }
    std::string pinCode = it->second;
    pinCodeMap_.erase(sessionId);
    return pinCode;
}

bool SecurityAdapter::Init(std::shared_ptr<IdentityInfo> identityInfo, std::shared_ptr<MessageConfig> messageConfig)
{
    if (isInit_) {
        IOTC_LOGW("SecurityAdapter::Init already init");
        return true;
    }
    if (!identityInfo || !messageConfig) {
        IOTC_LOGE("SecurityAdapter::Init identityInfo or messageConfig is null");
        return false;
    }
    localIdentityInfo_ = identityInfo;
    messageConfig_ = messageConfig;
    isInit_ = true;
    IOTC_LOGI("SecurityAdapter::Init success");
    return true;
}

bool SecurityAdapter::IsInit(SpekeNegotiateCallback* callback) const
{
    if (!isInit_) {
        IOTC_LOGE("SecurityAdapter::IsInit not init");
        if (callback != nullptr) {
            callback->OnFailure(ReturnCode::NOT_INIT, "not init");
        }
        return false;
    }
    if (localIdentityInfo_ == nullptr) {
        IOTC_LOGE("SecurityAdapter::IsInit localIdentityInfo is null");
        if (callback != nullptr) {
            callback->OnFailure(ReturnCode::INVALID_PARAMETERS, "local identityInfo is null");
        }
        return false;
    }
    return true;
}

std::string SecurityAdapter::ClientNegotiateSpeke(const std::string& pinCode, IdentityInfo* peerIdentityInfo,
    std::shared_ptr<SpekeNegotiateCallback> callback, uint32_t protocolVersion)
{
    if (!callback) {
        IOTC_LOGE("SecurityAdapter::ClientNegotiateSpeke callback is null");
        return "";
    }

    if (pinCode.empty() || peerIdentityInfo == nullptr) {
        IOTC_LOGE("SecurityAdapter::ClientNegotiateSpeke invalid param");
        callback->OnFailure(ReturnCode::INVALID_PARAMETERS, "invalid param");
        return "";
    }

    std::string sessionId = GenerateSessionId();
    IOTC_LOGI("SecurityAdapter::ClientNegotiateSpeke sessionId=%{public}s ver=%{public}u",
        sessionId.c_str(), protocolVersion);

    if (!IsInit(callback.get())) {
        return "";
    }

    auto callbackImpl = std::make_shared<AuthCallbackMethods>(callback, protocolVersion);

    ParameterBuilder builder(sessionId);
    builder.SetCallbackMethods(callbackImpl);
    builder.SetLocalIdentityInfo(localIdentityInfo_);
    builder.SetPeerIdentityInfo(peerIdentityInfo);
    builder.SetProtocolVersion(protocolVersion);
    std::shared_ptr<OperationParameter> parameter(builder.Build());

    int32_t returnCode = HwDeviceAuthManager::GetInstance().GetSessionKeyWithPin(
        parameter, pinCode, GlobalParams::SESSION_KEY_LENGTH);

    if (returnCode != ReturnCode::REQUEST_ACCEPTED) {
        IOTC_LOGE("SecurityAdapter::ClientNegotiateSpeke start request error, ret=%{public}d", returnCode);
        callback->OnFailure(returnCode, "start request error");
    }

    return sessionId;
}

void SecurityAdapter::ProcessReceivedMsg(const std::string& request, IdentityInfo* peerIdentityInfo,
    uint32_t protocolVersion)
{
    IOTC_LOGI("SecurityAdapter::ProcessReceivedMsg ver=%{public}u", protocolVersion);
    if (request.empty()) {
        IOTC_LOGE("SecurityAdapter::ProcessReceivedMsg request is empty");
        return;
    }

    std::string sessionId = "";
    PassThroughData passThroughData(request, sessionId, protocolVersion);
    if (!IsInit(nullptr)) {
        IOTC_LOGE("SecurityAdapter::ProcessReceivedMsg passThroughData is null or not init");
        return;
    }
    sessionId = passThroughData.GetSessionId();
    if (sessionId.empty()) {
        // INFORM_MESSAGE 等错误响应不带 sessionId，回退到当前唯一 pending 请求
        sessionId = RequestManager::GetInstance().GetOnlyRequestSessionId();
        IOTC_LOGW("SecurityAdapter::ProcessReceivedMsg sessionId missing in response, fallback to pending=%{public}s",
            sessionId.c_str());
    }
    auto callbackImpl = std::make_shared<AuthCallbackMethods>(emptyCallback_, protocolVersion);
    ParameterBuilder builder(sessionId);
    builder.SetCallbackMethods(callbackImpl);
    builder.SetLocalIdentityInfo(localIdentityInfo_);
    builder.SetPeerIdentityInfo(peerIdentityInfo);
    std::shared_ptr<OperationParameter> parameter(builder.Build());

    std::string jsonData = passThroughData.GetSecurityDataObject();
    HwDeviceAuthManager::GetInstance().ProcessReceivedData(parameter, jsonData);
}

int32_t SecurityAdapter::CancelRequest(const std::string& sessionId)
{
    if (!IsInit(nullptr)) {
        return ReturnCode::INVALID_PARAMETERS;
    }
    int32_t result = HwDeviceAuthManager::GetInstance().CancelRequest(sessionId);
    IOTC_LOGI("SecurityAdapter::CancelRequest result=%{public}d", result);
    return result;
}

int32_t SecurityAdapter::GetSessionKeyWithPin(std::shared_ptr<OperationParameter> operationParams,
    const std::string& pinCode, int32_t keyLength)
{
    IOTC_LOGI("SecurityAdapter::GetSessionKeyWithPin");
    if (!IsInit(nullptr)) {
        return ReturnCode::NOT_INIT;
    }
    if (!operationParams || pinCode.empty()) {
        IOTC_LOGE("SecurityAdapter::GetSessionKeyWithPin invalid param");
        return ReturnCode::INVALID_PARAMETERS;
    }

    std::string sessionId = operationParams->GetSessionId();
    if (sessionId.empty()) {
        IOTC_LOGE("SecurityAdapter::GetSessionKeyWithPin sessionId is empty");
        return ReturnCode::INVALID_PARAMETERS;
    }

    pinCodeMap_[sessionId] = pinCode;
    return ReturnCode::SUCCESS;
}

int32_t SecurityAdapter::ProcessReceivedData(std::shared_ptr<OperationParameter> operationParams,
    const std::string& receivedData)
{
    IOTC_LOGI("SecurityAdapter::ProcessReceivedData");
    if (!IsInit(nullptr)) {
        return ReturnCode::NOT_INIT;
    }
    if (!operationParams || receivedData.empty()) {
        IOTC_LOGE("SecurityAdapter::ProcessReceivedData invalid param");
        return ReturnCode::INVALID_PARAMETERS;
    }
    return ReturnCode::SUCCESS;
}

void SecurityAdapter::Destroy()
{
    Clear();
}

void SecurityAdapter::Clear()
{
    localIdentityInfo_.reset();
    messageConfig_.reset();
    isInit_ = false;
    pinCodeMap_.clear();
}

std::shared_ptr<MessageConfig> SecurityAdapter::GetMessageConfig()
{
    return messageConfig_;
}

std::shared_ptr<IdentityInfo> SecurityAdapter::GetLocalIdentityInfo()
{
    return localIdentityInfo_;
}

} // namespace IotcManagement
} // namespace OHOS