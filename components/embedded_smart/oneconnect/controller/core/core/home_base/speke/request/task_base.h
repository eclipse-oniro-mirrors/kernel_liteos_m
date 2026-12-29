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

#ifndef TASK_BASE_H
#define TASK_BASE_H

#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <map>
#include <thread>
#include <mutex>
#include <atomic>
#include "status_base.h"
#include "task_feedback.h"
#include "operation_parameter.h"
#include "version_info.h"
#include "configured_version_info.h"
#include "global_params.h"
#include "message_code.h"
#include "security_adapter.h"
#include "message_config.h"
#include "iotc_json_object.h"
#include "common_util.h"
#include "iotc_log.h"
#include "payload_response.h"
#include "task_timer.h"

namespace OHOS {
namespace IotcManagement {

class TaskBase : public std::enable_shared_from_this<TaskBase> {
    friend class TimerTask;
public:
    TaskBase(std::shared_ptr<OperationParameter> operationParameter, std::shared_ptr<TaskFeedback> requestCallback);
    virtual ~TaskBase();

    virtual int32_t DoStart() = 0;

    virtual int32_t ProcessReceivedData(const std::string& receivedData);

    virtual void Init(const std::vector<uint8_t>& sessionKey);

    virtual void DoCancel();

    virtual bool IsSpekeTask() const;

    StatusBase* GetStatusBase() const;

    OperationParameter* GetOperationParameter() const;

    TaskFeedback* GetTaskFeedback() const;

protected:
    virtual int32_t ProcessReceived(uint16_t messageCode, const PayloadResponse* payload) = 0;

    virtual void DoStop(int32_t operationResult);

    int32_t SendPassThroughData(uint16_t messageCode, const std::string& sendPayload);

    bool CheckStatus(uint16_t messageCode);

    int32_t ParseAndCheckVersion(const VersionInfo* version);

    int32_t DetermineVersion(const VersionInfo* version);

    int32_t HandleInformMessage(const PayloadResponse* payload);

    VersionInfo GetVersionInfo() const;

    std::string GetCurrentVersion() const;

    uint32_t GetNegotiatedProtocol() const;

    void Clear();

    bool VersionAgreement(const VersionInfo* peerVersion);

    bool HandleVersionChange(const VersionInfo* peerVersionInfo);

    std::map<std::string, std::string> GetVersionInfoMap() const;

    static constexpr uint32_t RETURN_CODE_MASK = 0x0F000000;

private:
    bool IsWaitingForResponse(uint16_t messageCode) const;

    uint64_t ResetMessageTimer();

    void StartMessageTimer(uint16_t messageCode, const std::string& message,
        uint32_t maxCount, uint32_t periodMs, uint64_t generation);

    void StopMessageTimer();

protected:
    std::shared_ptr<OperationParameter> sessionInfo_;
    std::shared_ptr<TaskFeedback> requestCallback_;
    std::shared_ptr<StatusBase> taskStatus_;
    std::vector<uint8_t> sessionKey_;
    std::string currentVersion_;
    uint32_t negotiatedProtocol_;

private:
    std::mutex messageTimerMutex_;
    std::unique_ptr<TimerTask> messageTimerTask_;
    uint64_t messageTimerGeneration_ {0};
};

} // namespace IotcManagement
} // namespace OHOS

#endif // TASK_BASE_H
