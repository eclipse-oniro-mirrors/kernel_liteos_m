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

#include "request_base.h"
#include "iotc_log.h"
#include "global_params.h"
#include "return_code.h"
#include "request_manager.h"
#include "speke_task.h"
#include "iotc_json_object.h"
#include "iotc_constants.h"
#include "common_util.h"

namespace OHOS {
namespace IotcManagement {

RequestBase::RequestBase(std::shared_ptr<OperationParameter> operationParams, uint32_t timeoutDelay)
    : mRequestStatus_(nullptr), mRequestOperation_(-1), mCurrentTask_(nullptr)
{
    mCallbackHandler_ = operationParams->GetCallbackHandler();
    mSessionId_ = operationParams->GetSessionId();

    uint32_t taskTimeoutDelay = GlobalParams::BIND_TIMEOUT;
    if (timeoutDelay > 0) {
        taskTimeoutDelay = timeoutDelay;
    }
    StartTimer(taskTimeoutDelay);
}

RequestBase::~RequestBase()
{
    delayedTimer_->Stop();
}

void RequestBase::StartTimer(uint32_t timeoutDelay)
{
    if (delayedTimer_) {
        delayedTimer_->Stop();
    }
    delayedTimer_ = std::unique_ptr<DelayedTimer>(new DelayedTimer(timeoutDelay, [this]() {
        this->RemindTask();
    }));
    delayedTimer_->Start();
}

void RequestBase::StopTimer()
{
    if (delayedTimer_) {
        delayedTimer_->Stop();
    }
}

bool RequestBase::FinishRequest(int32_t operationResult, const std::vector<uint8_t>& returnData, bool cancelTask)
{
    bool expected = false;
    if (!finished_.compare_exchange_strong(expected, true)) {
        IOTC_LOGW("RequestBase::FinishRequest ignored duplicate terminal result: %{public}d", operationResult);
        return false;
    }

    // Removing the manager entry may release the last external reference.
    // Keep the request alive until cleanup and callback delivery are complete.
    auto keepAlive = weak_from_this().lock();
    if (!keepAlive) {
        IOTC_LOGW("RequestBase::FinishRequest request is not shared-managed");
    }
    const std::string sessionId = mSessionId_;
    const int32_t operation = mRequestOperation_;
    auto callbackHandler = mCallbackHandler_;

    if (cancelTask) {
        if (mRequestStatus_ != nullptr) {
            mRequestStatus_->Halt();
        }
        if (mCurrentTask_ != nullptr) {
            mCurrentTask_->DoCancel();
        }
    }

    StopTimer();
    RequestManager::GetInstance().DeleteRequest(sessionId);
    if (callbackHandler) {
        callbackHandler->OnOperationFinished(sessionId, operation, operationResult, returnData);
    }
    return true;
}

void RequestBase::OnTaskHalted(int32_t operationResult)
{
    IOTC_LOGI("RequestBase::OnTaskHalted");
    if (finished_.load() || mRequestStatus_ == nullptr || mRequestStatus_->IsCanceled() ||
        mRequestStatus_->IsFinished()) {
        return;
    }
    Halt(operationResult);
}

void RequestBase::OnTaskFinished(int32_t operationResult, const std::vector<uint8_t>& returnData)
{
    IOTC_LOGI("RequestBase::OnTaskFinished");
    if (finished_.load() || mRequestStatus_ == nullptr || mRequestStatus_->IsCanceled() ||
        mRequestStatus_->IsFinished()) {
        return;
    }

    if (!mTaskList_.empty()) {
        mTaskList_.erase(mTaskList_.begin());
    }

    if (operationResult != ReturnCode::SUCCESS && !mTaskList_.empty()) {
        InformPeerAndCancel(operationResult);
        return;
    }

    if (mCurrentTask_ != nullptr && mCurrentTask_->IsSpekeTask()) {
        mCallbackHandler_->OnSessionKeyReturned(mSessionId_, returnData);
    }

    if (!mTaskList_.empty()) {
        mCurrentTask_ = mTaskList_.front();
        if (mCurrentTask_ != nullptr) {
            mCurrentTask_->Init(returnData);
            if (mRequestStatus_->IsClient()) {
                int32_t ret = mCurrentTask_->DoStart();
                if (ret != ReturnCode::SUCCESS) {
                    Halt(ret);
                }
            }
        }
    } else {
        mRequestStatus_->NextStatus();
        IOTC_LOGD("RequestBase::OnTaskFinished next status");
        DoStop(operationResult, returnData);
    }
}

bool RequestBase::OnDataTransmit(const std::string& sessionId, const std::vector<uint8_t>& data)
{
    IOTC_LOGI("RequestBase::OnDataTransmit");
    if (mCallbackHandler_) {
        return mCallbackHandler_->OnDataTransmit(sessionId, data);
    }
    return false;
}

std::string RequestBase::GetSessionId() const
{
    return mSessionId_;
}

std::shared_ptr<StatusBase> RequestBase::GetRequestStatus() const
{
    return mRequestStatus_;
}

void RequestBase::DoStart()
{
    IOTC_LOGI("RequestBase::DoStart");
    if (mTaskList_.empty()) {
        IOTC_LOGE("RequestBase::DoStart mTaskList_ is empty");
        return;
    }
    mCurrentTask_ = mTaskList_.front();
    if (mCurrentTask_ == nullptr) {
        IOTC_LOGE("RequestBase::DoStart mCurrentTask_ is null");
        return;
    }
    int32_t ret = mCurrentTask_->DoStart();
    if (ret == ReturnCode::SUCCESS) {
        if (mRequestStatus_ != nullptr) {
            mRequestStatus_->NextStatus();
        }
    } else {
        Halt(ret);
    }
}

void RequestBase::DoStop(int32_t operationResult, const std::vector<uint8_t>& returnData)
{
    IOTC_LOGI("RequestBase::DoStop");
    if (FinishRequest(operationResult, returnData, false)) {
        IOTC_LOGD("RequestBase::DoStop return operation result to caller");
    }
}

void RequestBase::Halt(int32_t operationResult)
{
    IOTC_LOGE("RequestBase::Halt, operationResult: %{public}d", operationResult);
    if (FinishRequest(operationResult, std::vector<uint8_t>{}, true)) {
        IOTC_LOGE("RequestBase::Halt request is canceled because of exceptions");
    }
}

void RequestBase::InformPeerAndCancel(int32_t operationResult)
{
    if (mCallbackHandler_) {
        IotcJsonObject* sendData = IotcJsonObject::CreateObject();
        if (sendData != nullptr && sendData->GetJsonObject() != nullptr) {
            sendData->AddNumber2Obj(CommonConstants::KEY_MESSAGE, MessageCode::INFORM_MESSAGE);
            IotcJsonObject* payload = IotcJsonObject::CreateObject();
            if (payload != nullptr && payload->GetJsonObject() != nullptr) {
                payload->AddNumber2Obj(CommonConstants::KEY_ERROR_CODE, operationResult);
                sendData->AddItem2Obj(CommonConstants::KEY_PAYLOAD, *payload);
                std::string jsonStr = sendData->Print2String();
                std::vector<uint8_t> sendBytes = CommonUtil::StringToBytes(jsonStr);
                mCallbackHandler_->OnDataTransmit(mSessionId_, sendBytes);
                IOTC_LOGD("RequestBase::InformPeerAndCancel send passThrough data of request");
                delete payload;
            }
            sendData->DeleteJson();
            delete sendData;
        }
    }
    Halt(operationResult);
}

void RequestBase::DoCancel()
{
    IOTC_LOGI("RequestBase::DoCancel, status: %{public}d",
        mRequestStatus_ != nullptr ? mRequestStatus_->GetStatus() : -1);
    if (FinishRequest(ReturnCode::CANCELED, std::vector<uint8_t>{}, true)) {
        IOTC_LOGI("RequestBase::DoCancel request is canceled as demanded");
    }
}

int32_t RequestBase::ProcessReceivedData(const std::string& receivedData)
{
    if (finished_.load() || mRequestStatus_ == nullptr || mRequestStatus_->IsFinished() ||
        mRequestStatus_->IsCanceled()) {
        IOTC_LOGW("RequestBase::ProcessReceivedData receive data to death request");
        OnTaskHalted(ReturnCode::INVALID_PARAMETERS);
        return ReturnCode::REQUEST_NOT_FOUND;
    }

    if (mTaskList_.empty()) {
        IOTC_LOGE("RequestBase::ProcessReceivedData mTaskList_ is empty");
        OnTaskHalted(ReturnCode::INVALID_PARAMETERS);
        return ReturnCode::INVALID_PARAMETERS;
    }

    mCurrentTask_ = mTaskList_.front();

    if (mCurrentTask_ == nullptr) {
        IOTC_LOGE("RequestBase::ProcessReceivedData mCurrentTask_ is null");
        InformPeerAndCancel(ReturnCode::FAILED);
        return ReturnCode::FAILED;
    }

    int32_t ret = mCurrentTask_->ProcessReceivedData(receivedData);
    if (ret != ReturnCode::SUCCESS) {
        IOTC_LOGE("RequestBase::ProcessReceivedData task failed ret=%{public}d", ret);
        OnTaskHalted(ret);
    }
    return ret;
}

void RequestBase::RemindTask()
{
    IOTC_LOGI("RequestBase::RemindTask request timeout");
    auto keepAlive = weak_from_this().lock();
    if (!keepAlive) {
        IOTC_LOGW("RequestBase::RemindTask request already released");
        return;
    }
    if (mRequestStatus_ == nullptr || mRequestStatus_->IsCanceled() || mRequestStatus_->IsFinished() ||
        finished_.load()) {
        return;
    }
    if (FinishRequest(ReturnCode::TIMEOUT, std::vector<uint8_t>{}, true)) {
        IOTC_LOGI("RequestBase::RemindTask release task success");
    }
}

} // namespace IotcManagement
} // namespace OHOS
