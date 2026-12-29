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

#include <string>
#include "speke_negotiate_adapter.h"
#include "iotc_log.h"
#include "iotc_constants.h"
#include "iotc_json_object.h"
#include "e2e_security_api.h"

namespace OHOS {
namespace IotcManagement {

SpekeNegotiateAdapter::SpekeNegotiateAdapter(std::shared_ptr<SpekeTransferLayer> transferLayer, int32_t protocolType)
    : mSessionId_(""), mDevicePin_(""), mDeviceId_(""),
      mTransferLayer_(transferLayer), mResultCallback_(nullptr),
      securityCipher_(nullptr), mProtocolType_(protocolType),
      mProtocolVersion_(CommonConstants::PROTOCOL_VERSION_V1)
{
}

SpekeNegotiateAdapter::~SpekeNegotiateAdapter()
{
    std::shared_ptr<SecurityCipher> securityCipher;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        securityCipher = std::move(securityCipher_);
    }
    if (securityCipher) {
        E2eSecurityApi::DestorySpeke(securityCipher);
    }
}

void SpekeNegotiateAdapter::StartSpekeNegotiate(std::shared_ptr<SpekeRequest> spekeRequest,
    std::shared_ptr<ResultCallback> callback)
{
    if (stopped_.load()) {
        IOTC_LOGW("SpekeNegotiateAdapter::StartSpekeNegotiate already stopped");
        return;
    }
    if (!callback) {
        IOTC_LOGW("SpekeNegotiateAdapter::StartSpekeNegotiate callback is null");
        return;
    }

    if (!spekeRequest) {
        IOTC_LOGW("SpekeNegotiateAdapter::StartSpekeNegotiate spekeRequest is null");
        callback->OnFailure(CommonConstants::COMMON_FAILED);
        return;
    }

    IOTC_LOGI("SpekeNegotiateAdapter::StartSpekeNegotiate");

    mDevicePin_ = spekeRequest->GetPinCode();
    mDeviceId_ = spekeRequest->GetDeviceId();
    mProtocolVersion_ = spekeRequest->GetProtocolVersion();
    mResultCallback_ = callback;

    StartBindDevice();
}

void SpekeNegotiateAdapter::StopSpekeNegotiate()
{
    IOTC_LOGI("SpekeNegotiateAdapter::StopSpekeNegotiate protocolType=%{public}d", mProtocolType_);
    stopped_.store(true);
    terminalNotified_.store(true);

    std::string sessionId;
    std::shared_ptr<SecurityCipher> securityCipher;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        sessionId = std::move(mSessionId_);
        securityCipher = std::move(securityCipher_);
    }
    cancelPending_.store(sessionId.empty());
    if (!sessionId.empty()) {
        E2eSecurityApi::CancelNegotiateSpeke(sessionId, mProtocolType_);
    }
    if (securityCipher) {
        E2eSecurityApi::DestorySpeke(securityCipher);
    }
}

std::vector<uint8_t> SpekeNegotiateAdapter::EncryptData(const std::vector<uint8_t>& data)
{
    std::shared_ptr<SecurityCipher> securityCipher;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        securityCipher = securityCipher_;
    }
    if (data.empty() || !securityCipher) {
        IOTC_LOGE("SpekeNegotiateAdapter::EncryptData data or securityCipher_ is null");
        return {};
    }
    IOTC_LOGI("SpekeNegotiateAdapter::EncryptData");
    return E2eSecurityApi::EncryptData(securityCipher, data);
}

std::vector<uint8_t> SpekeNegotiateAdapter::DecryptData(const std::vector<uint8_t>& data)
{
    std::shared_ptr<SecurityCipher> securityCipher;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        securityCipher = securityCipher_;
    }
    if (data.empty() || !securityCipher) {
        IOTC_LOGE("SpekeNegotiateAdapter::DecryptData data or securityCipher_ is null");
        return {};
    }
    IOTC_LOGI("SpekeNegotiateAdapter::DecryptData");
    return E2eSecurityApi::DecryptData(securityCipher, data);
}

std::string SpekeNegotiateAdapter::GetSessionId() const
{
    std::lock_guard<std::mutex> lock(stateMutex_);
    return mSessionId_;
}

void SpekeNegotiateAdapter::StartBindDevice()
{
    IOTC_LOGI("SpekeNegotiateAdapter::StartBindDevice protocolType=%{public}d", mProtocolType_);
    if (stopped_.load()) {
        return;
    }
    std::weak_ptr<SpekeNegotiateAdapter> weakThis(shared_from_this());
    auto callback = std::make_shared<SpekeNegotiateCallbackImpl>();

    callback->onSuccess = [weakThis](std::shared_ptr<SecurityCipher> securityCipher) {
        auto self = weakThis.lock();
        if (!self) {
            IOTC_LOGW("onSuccess: adapter already destroyed");
            return;
        }
        if (!securityCipher) {
            IOTC_LOGW("SpekeNegotiateCallbackImpl::OnSuccess securityCipher is null");
            if (!self->terminalNotified_.exchange(true) && self->mResultCallback_) {
                self->mResultCallback_->OnFailure(CommonConstants::COMMON_FAILED);
            }
            return;
        }
        if (self->terminalNotified_.exchange(true)) {
            IOTC_LOGW("SpekeNegotiateCallbackImpl::OnSuccess terminal result already notified");
            return;
        }
        {
            std::lock_guard<std::mutex> lock(self->stateMutex_);
            self->securityCipher_ = securityCipher;
        }
        if (self->mResultCallback_) {
            IOTC_LOGI("SpekeNegotiateCallbackImpl::OnSuccess callback");
            self->mResultCallback_->OnSuccess(CommonConstants::COMMON_SUCCESS, CommonConstants::EMPTY_STRING);
        }
    };

    callback->onFailure = [weakThis](int32_t errorCode, const std::string& errorMessage) {
        (void)errorMessage;
        IOTC_LOGE("speke onFailure code: %{public}d", errorCode);
        auto self = weakThis.lock();
        if (!self) {
            IOTC_LOGW("onFailure: adapter already destroyed");
            return;
        }
        if (self->terminalNotified_.exchange(true)) {
            IOTC_LOGW("SpekeNegotiateCallbackImpl::OnFailure terminal result already notified");
            return;
        }
        if (self->mResultCallback_) {
            self->mResultCallback_->OnFailure(errorCode);
        }
    };

    callback->toPeerData = [weakThis](const std::string& peerData) {
        IOTC_LOGI("SpekeNegotiateCallbackImpl::ToPeerData requestBody len=%{public}zu", peerData.size());
        auto self = weakThis.lock();
        if (!self) {
            IOTC_LOGW("onFailure: adapter already destroyed");
            return;
        }
        if (peerData.empty()) {
            IOTC_LOGW("SpekeNegotiateCallbackImpl::ToPeerData peerData is empty");
            return;
        }
        self->TransferLayerSend(peerData);
    };
    std::string sessionId = StartNegotiateSpeke(mProtocolType_, mDevicePin_, mDeviceId_, callback, mProtocolVersion_);
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        mSessionId_ = sessionId;
    }
    if (cancelPending_.exchange(false) && !sessionId.empty()) {
        E2eSecurityApi::CancelNegotiateSpeke(sessionId, mProtocolType_);
        std::lock_guard<std::mutex> lock(stateMutex_);
        mSessionId_.clear();
    }
    if (sessionId.empty()) {
        IOTC_LOGE("SpekeNegotiateAdapter::StartBindDevice start negotiate failed");
        if (!terminalNotified_.exchange(true) && mResultCallback_) {
            mResultCallback_->OnFailure(CommonConstants::COMMON_FAILED);
        }
    }
}

std::string SpekeNegotiateAdapter::StartNegotiateSpeke(int32_t spekeType, const std::string& pinCode,
    const std::string& deviceId, std::shared_ptr<SpekeNegotiateCallback> negotiateCallback,
    uint32_t protocolVersion)
{
    IOTC_LOGI("SpekeNegotiateAdapter::StartNegotiateSpeke ver=%{public}u", protocolVersion);
    return E2eSecurityApi::StartNegotiateSpeke(pinCode, deviceId, negotiateCallback, spekeType,
        protocolVersion);
}

void SpekeNegotiateAdapter::TransferLayerSend(const std::string& requestBody)
{
    if (stopped_.load()) {
        return;
    }
    std::weak_ptr<SpekeNegotiateAdapter> weakThis(shared_from_this());
    auto wrapper = std::make_shared<TransferResponseCallbackImpl>();
    wrapper->onResponse = [weakThis](const std::string& response) {
        IOTC_LOGI("SpekeNegotiateAdapter::TransferLayerSend response length=%{public}zu", response.length());
        auto self = weakThis.lock();
        if (!self) {
            IOTC_LOGW("onFailure: adapter already destroyed");
            return;
        }
        if (self->stopped_.load()) {
            return;
        }
        if (response.empty() || self->mDeviceId_.empty()) {
            IOTC_LOGW("SpekeNegotiateAdapter::TransferLayerSend params invalid");
            return;
        }
        self->ProcessReceivedSpekeMsg(response);
    };
    wrapper->onFailure = [weakThis](int32_t errorCode) {
        auto self = weakThis.lock();
        if (!self) {
            IOTC_LOGW("onFailure: adapter already destroyed");
            return;
        }
        self->ProcessTransferFailure(errorCode);
    };
    mTransferLayer_->Send(requestBody, wrapper);
}

void SpekeNegotiateAdapter::ProcessReceivedSpekeMsg(const std::string& response)
{
    IOTC_LOGI("SpekeNegotiateAdapter::ProcessReceivedSpekeMsg response len=%{public}zu protocolType=%{public}d ver=%{public}u",
        response.length(), mProtocolType_, mProtocolVersion_);

    if (!response.empty()) {
        E2eSecurityApi::ProcessReceivedSpekeMsg(mDeviceId_, response, mProtocolType_, mProtocolVersion_);
    } else {
        IOTC_LOGE("SpekeNegotiateAdapter::ProcessReceivedSpekeMsg responseJson is null");
    }
}

void SpekeNegotiateAdapter::ProcessTransferFailure(int32_t errorCode)
{
    if (errorCode == CommonConstants::COMMON_SUCCESS) {
        errorCode = CommonConstants::COMMON_FAILED;
    }
    if (terminalNotified_.exchange(true)) {
        IOTC_LOGW("SpekeNegotiateAdapter::ProcessTransferFailure terminal result already notified");
        return;
    }

    std::string sessionId;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        sessionId = mSessionId_;
        if (!sessionId.empty()) {
            mSessionId_.clear();
        }
    }
    if (sessionId.empty()) {
        cancelPending_.store(true);
    } else {
        E2eSecurityApi::CancelNegotiateSpeke(sessionId, mProtocolType_);
    }
    if (mResultCallback_) {
        mResultCallback_->OnFailure(errorCode);
    }
}

} // namespace IotcManagement
} // namespace OHOS
