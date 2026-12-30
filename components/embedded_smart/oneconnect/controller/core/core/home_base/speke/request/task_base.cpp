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

#include "task_base.h"
#include "task_timer.h"
#include "return_code.h"
#include "cJSON.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

TaskBase::TaskBase(std::shared_ptr<OperationParameter> operationParameter, std::shared_ptr<TaskFeedback> requestCallback)
    : sessionInfo_(operationParameter), requestCallback_(requestCallback), taskStatus_(nullptr)
{
    uint32_t protocolVersion = CommonConstants::PROTOCOL_VERSION_V1;
    if (sessionInfo_ != nullptr) {
        protocolVersion = sessionInfo_->GetProtocolVersion();
    }
    negotiatedProtocol_ = protocolVersion;
    currentVersion_ = (protocolVersion == CommonConstants::PROTOCOL_VERSION_V2)
        ? CommonConstants::VERSION_V2
        : ConfiguredVersionInfo::GetDefaultVersion();
    sessionKey_.resize(GlobalParams::SESSION_KEY_LENGTH);
}

TaskBase::~TaskBase()
{
    StopMessageTimer();
}

StatusBase* TaskBase::GetStatusBase() const
{   
    return !taskStatus_ ? nullptr : taskStatus_.get();
}

OperationParameter* TaskBase::GetOperationParameter() const
{   
    return !sessionInfo_ ? nullptr : sessionInfo_.get();
}

TaskFeedback* TaskBase::GetTaskFeedback() const {
    return !requestCallback_ ? nullptr : requestCallback_.get();
}

void TaskBase::Init(const std::vector<uint8_t>& sessionKey)
{
    if (!sessionKey.empty()) {
        sessionKey_ = sessionKey;
    }
}

void TaskBase::DoCancel()
{
    IOTC_LOGI("TaskBase::DoCancel");
    if (taskStatus_ != nullptr) {
        taskStatus_->Halt();
    }
    Clear();
}

bool TaskBase::IsSpekeTask() const
{
    return false;
}

void TaskBase::DoStop(int32_t operationResult)
{
    StopMessageTimer();
    requestCallback_->OnTaskFinished(operationResult, sessionKey_);
    Clear();
}

VersionInfo TaskBase::GetVersionInfo() const
{
    return VersionInfo::ConstructorByOther(
        currentVersion_,
        ConfiguredVersionInfo::GetMinVersion(),
        ConfiguredVersionInfo::GetSupportVersions()
    );
}

std::map<std::string, std::string> TaskBase::GetVersionInfoMap() const
{
    VersionInfo versionInfo = GetVersionInfo();
    return versionInfo.GetJsonVersionInfo();
}

std::string TaskBase::GetCurrentVersion() const
{
    return currentVersion_;
}

uint32_t TaskBase::GetNegotiatedProtocol() const
{
    return negotiatedProtocol_;
}

bool TaskBase::CheckStatus(uint16_t messageCode)
{
    if (taskStatus_ == nullptr) {
        IOTC_LOGW("TaskBase::CheckStatus taskStatus_ is null");
        return false;
    }
    if (taskStatus_->IsCanceled() || taskStatus_->IsFinished()) {
        return false;
    }
    if (messageCode == MessageCode::INFORM_MESSAGE || taskStatus_->IsTaskStatusMatch(messageCode)) {
        return true;
    }
    return false;
}

void TaskBase::Clear()
{
    StopMessageTimer();
    if (!sessionKey_.empty()) {
        std::fill(sessionKey_.begin(), sessionKey_.end(), 0);
    }
}

bool TaskBase::IsWaitingForResponse(uint16_t messageCode) const
{
    if (taskStatus_ == nullptr || taskStatus_->IsCanceled() || taskStatus_->IsFinished()) {
        return false;
    }
    if (messageCode == static_cast<uint16_t>(MessageCode::SPEKE_REQUEST)) {
        return taskStatus_->GetStatus() == static_cast<uint16_t>(MessageCode::SPEKE_RESPONSE);
    }
    if (messageCode == static_cast<uint16_t>(MessageCode::SPEKE_CLIENT_CONFIRM)) {
        return taskStatus_->GetStatus() == static_cast<uint16_t>(MessageCode::SPEKE_SERVER_CONFIRM);
    }
    return false;
}

uint64_t TaskBase::ResetMessageTimer()
{
    std::unique_ptr<TimerTask> timer;
    uint64_t generation = 0;
    {
        std::lock_guard<std::mutex> lock(messageTimerMutex_);
        timer = std::move(messageTimerTask_);
        generation = ++messageTimerGeneration_;
    }
    if (timer) {
        timer->Stop();
    }
    return generation;
}

void TaskBase::StartMessageTimer(uint16_t messageCode, const std::string& message,
    uint32_t maxCount, uint32_t periodMs, uint64_t generation)
{
    auto timer = std::make_unique<TimerTask>(weak_from_this(), messageCode, message, maxCount, periodMs);
    std::lock_guard<std::mutex> lock(messageTimerMutex_);
    if (generation != messageTimerGeneration_ || !IsWaitingForResponse(messageCode)) {
        return;
    }
    messageTimerTask_ = std::move(timer);
    messageTimerTask_->Start();
}

void TaskBase::StopMessageTimer()
{
    ResetMessageTimer();
}

bool TaskBase::HandleVersionChange(const VersionInfo* peerVersionInfo)
{
    std::string targetVersion = peerVersionInfo->GetCurrentVersion();
    std::vector<std::string> supportVersions = ConfiguredVersionInfo::GetSupportVersions();

    for (const auto& version : supportVersions) {
        if (version == targetVersion) {
            currentVersion_ = peerVersionInfo->GetCurrentVersion();
            return true;
        }
    }
    return false;
}

bool TaskBase::VersionAgreement(const VersionInfo* peerVersion)
{
    std::string peerVersionInfo = peerVersion->GetCurrentVersion();
    if (peerVersionInfo.empty()) {
        IOTC_LOGE("TaskBase::VersionAgreement peerversion null");
        return false;
    }

    if (currentVersion_ == peerVersionInfo) {
        IOTC_LOGI("TaskBase::VersionAgreement equal");
        return true;
    }

    std::vector<std::string> supportVersions = ConfiguredVersionInfo::GetSupportVersions();
    for (const auto& version : supportVersions) {
        if (version == peerVersionInfo) {
            currentVersion_ = peerVersionInfo;
            return true;
        }
    }

    if (currentVersion_ < peerVersion->GetSupportMinVersion()) {
        IOTC_LOGE("TaskBase::VersionAgreement mCurrentVersion: %{public}s, peerVersionMin: %{public}s",
            currentVersion_.c_str(), peerVersion->GetSupportMinVersion().c_str());
        return false;
    }

    std::vector<std::string> peerSupportVersions = peerVersion->GetSupportVersionList();
    if (peerSupportVersions.empty()) {
        IOTC_LOGE("TaskBase::VersionAgreement peerSupportVersions null or 0");
        return false;
    }

    currentVersion_ = "";
    for (const auto& peerSupportVersion : peerSupportVersions) {
        for (const auto& version : supportVersions) {
            if (peerSupportVersion == version &&
                (currentVersion_.empty() || (peerSupportVersion > currentVersion_))) {
                currentVersion_ = peerSupportVersion;
            }
        }
    }
    return !currentVersion_.empty();
}

int32_t TaskBase::ParseAndCheckVersion(const VersionInfo* version)
{
    if (version == nullptr) {
        IOTC_LOGE("TaskBase::ParseAndCheckVersion version is null");
        return ReturnCode::BAD_PAYLOAD;
    }
    if (!VersionAgreement(version)) {
        IOTC_LOGE("TaskBase::ParseAndCheckVersion version agreement failed");
        return ReturnCode::UNSUPPORTED_VERSION;
    }
    return ReturnCode::SUCCESS;
}

int32_t TaskBase::DetermineVersion(const VersionInfo* version)
{
    if (version == nullptr) {
        IOTC_LOGE("TaskBase::DetermineVersion version is null");
        return ReturnCode::BAD_PAYLOAD;
    }
    std::string peerCurrentVersion = version->GetCurrentVersion();
    if ((peerCurrentVersion != currentVersion_) && !HandleVersionChange(version)) {
        IOTC_LOGE("TaskBase::DetermineVersion determine version agreement failed");
        return ReturnCode::UNSUPPORTED_VERSION;
    }
    negotiatedProtocol_ = (currentVersion_ == CommonConstants::VERSION_V2)
        ? CommonConstants::PROTOCOL_VERSION_V2
        : CommonConstants::PROTOCOL_VERSION_V1;
    return ReturnCode::SUCCESS;
}

int32_t TaskBase::HandleInformMessage(const PayloadResponse* payload)
{
    if (payload == nullptr) {
        IOTC_LOGE("TaskBase::HandleInformMessage payload is null");
        requestCallback_->OnTaskHalted(ReturnCode::BAD_PAYLOAD);
        return ReturnCode::BAD_PAYLOAD;
    }
    int32_t errorCode = payload->GetErrorCode();
    IOTC_LOGI("TaskBase::HandleInformMessage ReturnCode from peer: 0x%{public}x", errorCode);
    requestCallback_->OnTaskHalted(errorCode | RETURN_CODE_MASK);
    return ReturnCode::SUCCESS;
}

int32_t TaskBase::SendPassThroughData(uint16_t messageCode, const std::string& sendPayload)
{
    if (taskStatus_ != nullptr && taskStatus_->IsCanceled()) {
        IOTC_LOGE("TaskBase::SendPassThroughData task is cancel");
        return ReturnCode::CANCELED;
    }

    IotcJsonObject* sendData = IotcJsonObject::CreateObject();
    if (sendData == nullptr || sendData->GetJsonObject() == nullptr) {
        IOTC_LOGE("TaskBase::SendPassThroughData create sendData null");
        delete sendData;
        return ReturnCode::BAD_PAYLOAD;
    }
    IotcJsonObject* paylodData = IotcJsonObject::Parse(sendPayload);
    if (paylodData == nullptr || paylodData->GetJsonObject() == nullptr) {
        IOTC_LOGE("TaskBase::SendPassThroughData create paylodData null");
        delete paylodData;
        delete sendData;
        return ReturnCode::BAD_PAYLOAD;
    }
    sendData->AddNumber2Obj(CommonConstants::KEY_MESSAGE, messageCode);

    sendData->AddItem2Obj(CommonConstants::KEY_PAYLOAD, *paylodData);
    std::string jsonStr = sendData->Print2String();
    sendData->DeleteJson();
    delete sendData;
    std::vector<uint8_t> sendBytes = CommonUtil::StringToBytes(jsonStr);
    if (taskStatus_ != nullptr) {
        taskStatus_->NextStatus();
    }
    uint64_t timerGeneration = ResetMessageTimer();
    bool isSend = requestCallback_->OnDataTransmit(sessionInfo_->GetSessionId(), sendBytes);
    IOTC_LOGI("TaskBase::SendPassThroughData send request message: %{public}d", isSend);

    uint32_t maxCount = MessageConfig::DEFAULT_SPEKE_RESEND_MAX_COUNT;
    uint32_t period = MessageConfig::DEFAULT_SPEKE_RESEND_PERIOD;

    std::shared_ptr<MessageConfig> msgConfig = SecurityAdapter::GetInstance().GetMessageConfig();
    if (msgConfig != nullptr) {
        maxCount = msgConfig->GetSpekeResendMaxCount();
        period = msgConfig->GetSpekePeriod();
    }

    StartMessageTimer(messageCode, jsonStr, maxCount, period, timerGeneration);
    return ReturnCode::SUCCESS;
}

int32_t TaskBase::ProcessReceivedData(const std::string& receivedData)
{
    IotcJsonObject* jsonData = IotcJsonObject::Parse(receivedData);
    if (jsonData == nullptr || jsonData->GetJsonObject() == nullptr) {
        IOTC_LOGE("TaskBase::ProcessReceivedData failed to parse JSON");
        if (jsonData != nullptr) delete jsonData;
        return ReturnCode::BAD_PAYLOAD;
    }

    uint16_t messageCode = jsonData->GetNumber(CommonConstants::KEY_MESSAGE, 0);
    IOTC_LOGI("TaskBase::ProcessReceivedData messageCode: %{public}d", messageCode);
    if (!CheckStatus(messageCode)) {
        IOTC_LOGW("TaskBase::ProcessReceivedData receive insignificant passThrough data with mismatched message");
        delete jsonData;
        return ReturnCode::BAD_PAYLOAD;
    }

    IotcJsonObject* payloadObj = jsonData->GetObj(CommonConstants::KEY_PAYLOAD);
    if (payloadObj == nullptr || payloadObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("TaskBase::ProcessReceivedData bad payload in passThrough data");
        jsonData->DeleteJson();
        delete jsonData;
        return ReturnCode::BAD_PAYLOAD;
    }

    std::string payloadStr = payloadObj->Print2String();
    jsonData->DeleteJson();
    delete jsonData;
    StopMessageTimer();
    auto payloadResponse = PayloadResponse::FormJson(payloadStr);
    int32_t ret = ProcessReceived(messageCode, &payloadResponse);
    return ret;
}

} // namespace IotcManagement
} // namespace OHOS
