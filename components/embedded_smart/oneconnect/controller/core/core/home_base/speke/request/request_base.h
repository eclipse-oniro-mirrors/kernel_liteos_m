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

#ifndef REQUEST_BASE_H
#define REQUEST_BASE_H

#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <atomic>
#include "task_feedback.h"
#include "status_base.h"
#include "operation_parameter.h"
#include "delayed_timer.h"

namespace OHOS {
namespace IotcManagement {

class TaskBase;
class StatusBase;

class RequestBase : public TaskFeedback ,public std::enable_shared_from_this<RequestBase> {
public:
    RequestBase(std::shared_ptr<OperationParameter> operationParams, uint32_t timeoutDelay);
    virtual ~RequestBase();

    void OnTaskHalted(int32_t operationResult) override;

    void OnTaskFinished(int32_t operationResult, const std::vector<uint8_t>& returnData) override;

    bool OnDataTransmit(const std::string& sessionId, const std::vector<uint8_t>& data) override;

    void DoStart();

    void DoCancel();

    int32_t ProcessReceivedData(const std::string& receivedData);

    std::shared_ptr<StatusBase> GetRequestStatus() const;

    std::string GetSessionId() const;

protected:

    std::vector<TaskBase*> mTaskList_;
    std::shared_ptr<StatusBase> mRequestStatus_;
    int32_t mRequestOperation_;
    TaskBase* mCurrentTask_;

private:
    void DoStop(int32_t operationResult, const std::vector<uint8_t>& returnData);

    void Halt(int32_t operationResult);

    void InformPeerAndCancel(int32_t operationResult);

    void RemindTask();

    void StartTimer(uint32_t timeoutDelay);

    void StopTimer();

    bool FinishRequest(int32_t operationResult, const std::vector<uint8_t>& returnData, bool cancelTask);

    std::shared_ptr<HwDevAuthCallback> mCallbackHandler_;
    std::string mSessionId_;
    std::unique_ptr<DelayedTimer> delayedTimer_;
    std::atomic<bool> finished_ {false};
};

} // namespace IotcManagement
} // namespace OHOS

#endif // REQUEST_BASE_H
