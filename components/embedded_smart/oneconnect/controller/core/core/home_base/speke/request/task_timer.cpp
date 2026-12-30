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

#include "task_timer.h"
#include "iotc_log.h"
#include "task_base.h"
#include "message_code.h"
#include "common_util.h"

namespace OHOS {
namespace IotcManagement {

struct TimerTask::TimerState {
    TimerState(std::weak_ptr<TaskBase> task, uint16_t code, const std::string& data,
        uint32_t resendMaxCount, uint32_t resendPeriodMs)
        : delegate(std::move(task)), messageCode(code), message(data),
          maxCount(resendMaxCount), periodMs(resendPeriodMs == 0 ? 1 : resendPeriodMs)
    {}

    std::weak_ptr<TaskBase> delegate;
    uint16_t messageCode;
    std::string message;
    uint32_t maxCount;
    uint32_t periodMs;
    std::atomic<bool> running {false};
    std::mutex waitMutex;
    std::condition_variable waitCondition;
};

TimerTask::TimerTask(std::weak_ptr<TaskBase> delegate, uint16_t messageCode, const std::string& message,
              uint32_t maxCount, uint32_t periodMs)
    : state_(std::make_shared<TimerState>(std::move(delegate), messageCode, message, maxCount, periodMs))
{}

TimerTask::~TimerTask()
{
    Stop();
}

void TimerTask::Start()
{
    std::lock_guard<std::mutex> lock(threadMutex_);
    if (!state_ || state_->running.exchange(true)) {
        IOTC_LOGW("TimerTask already running");
        return;
    }
    workThread_ = std::thread(&TimerTask::RunLoop, state_);
}

void TimerTask::Stop()
{
    std::thread worker;
    {
        std::lock_guard<std::mutex> lock(threadMutex_);
        if (state_) {
            state_->running.store(false);
            state_->waitCondition.notify_all();
        }
        if (workThread_.joinable()) {
            worker = std::move(workThread_);
        }
    }
    if (!worker.joinable()) {
        return;
    }
    if (worker.get_id() == std::this_thread::get_id()) {
        worker.detach();
    } else {
        worker.join();
    }
}

void TimerTask::RunLoop(const std::shared_ptr<TimerState>& state)
{
    if (!state) {
        return;
    }
    uint32_t count = 0;
    while (state->running.load() && count < state->maxCount) {
        std::unique_lock<std::mutex> lock(state->waitMutex);
        bool stopped = state->waitCondition.wait_for(lock, std::chrono::milliseconds(state->periodMs),
            [state]() {
                return !state->running.load();
            });
        lock.unlock();
        if (stopped || !state->running.load()) {
            break;
        }

        auto delegate = state->delegate.lock();
        if (!delegate) {
            IOTC_LOGE("TimerTask delegate already destroyed");
            break;
        }

        if (!state->running.load() || !delegate->IsWaitingForResponse(state->messageCode)) {
            break;
        }
        TaskFeedback* feedback = delegate->GetTaskFeedback();
        OperationParameter* parameter = delegate->GetOperationParameter();
        if (feedback != nullptr && parameter != nullptr) {
            bool isSend = feedback->OnDataTransmit(
                parameter->GetSessionId(), CommonUtil::StringToBytes(state->message));
            IOTC_LOGI("TimerTask::Run resend message: %{public}d", isSend);
        }

        count++;
    }
    if (count >= state->maxCount && state->running.load()) {
        IOTC_LOGI("TimerTask::Run resend exceeded maximum for messageCode: %{public}d", state->messageCode);
    }
    state->running.store(false);
}

} // namespace IotcManagement
} // namespace OHOS
