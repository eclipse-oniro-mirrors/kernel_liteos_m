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

#include "countdown_timer.h"
#include "iotc_log.h"
#include <algorithm>

namespace OHOS {
namespace IotcManagement {

struct CountDownTimer::TimerState {
    uint32_t millisInFuture = 0;
    uint32_t countDownInterval = 0;
    uint32_t timeElapsed = 0;
    std::atomic<bool> running {false};
    std::mutex mutex;
    std::condition_variable cv;
    std::function<void(uint32_t interval)> tickCallback;
    std::function<void()> finishCallback;
};

CountDownTimer::CountDownTimer()
    : state_(std::make_shared<TimerState>())
{
}

CountDownTimer::~CountDownTimer()
{
    Cancel();
}

std::shared_ptr<CountDownTimer> CountDownTimer::Build(uint32_t millisInFuture, uint32_t countDownInterval)
{
    auto timer = std::make_shared<CountDownTimer>();
    std::lock_guard<std::mutex> lock(timer->state_->mutex);
    timer->state_->millisInFuture = millisInFuture;
    timer->state_->countDownInterval = countDownInterval;
    return timer;
}

std::shared_ptr<CountDownTimer> CountDownTimer::Start()
{
    uint32_t millisInFuture = 0;
    uint32_t countDownInterval = 0;
    {
        std::lock_guard<std::mutex> lock(threadMutex_);
        if (!state_ || state_->running.load()) {
            IOTC_LOGW("CountDownTimer already running");
            return shared_from_this();
        }
        if (timerThread_.joinable()) {
            if (timerThread_.get_id() == std::this_thread::get_id()) {
                IOTC_LOGW("CountDownTimer cannot restart from timer callback");
                return shared_from_this();
            }
            timerThread_.join();
        }
        std::lock_guard<std::mutex> stateLock(state_->mutex);
        state_->timeElapsed = 0;
        millisInFuture = state_->millisInFuture;
        countDownInterval = std::max(state_->countDownInterval, 1U);
        state_->countDownInterval = countDownInterval;
        state_->running.store(true);
        timerThread_ = std::thread(&CountDownTimer::TimerLoop, state_);
    }
    IOTC_LOGI("CountDownTimer started, millisInFuture=%{public}u, interval=%{public}u",
        millisInFuture, countDownInterval);
    return shared_from_this();
}

void CountDownTimer::Cancel()
{
    std::thread worker;
    {
        std::lock_guard<std::mutex> lock(threadMutex_);
        if (state_) {
            state_->running.store(false);
            state_->cv.notify_all();
        }
        if (timerThread_.joinable()) {
            worker = std::move(timerThread_);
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
    IOTC_LOGI("CountDownTimer cancelled");
}

std::shared_ptr<CountDownTimer> CountDownTimer::OnTick(std::function<void(uint32_t interval)> onTick)
{
    std::lock_guard<std::mutex> lock(state_->mutex);
    state_->tickCallback = std::move(onTick);
    return shared_from_this();
}

std::shared_ptr<CountDownTimer> CountDownTimer::OnFinish(std::function<void()> onFinish)
{
    std::lock_guard<std::mutex> lock(state_->mutex);
    state_->finishCallback = std::move(onFinish);
    return shared_from_this();
}

void CountDownTimer::TimerLoop(const std::shared_ptr<TimerState>& state)
{
    if (!state) {
        return;
    }
    while (state->running.load()) {
        std::function<void(uint32_t)> tickCallback;
        std::function<void()> finishCallback;
        uint32_t interval = 0;
        bool finished = false;
        {
            std::unique_lock<std::mutex> lock(state->mutex);
            interval = state->countDownInterval;
            bool stopped = state->cv.wait_for(lock, std::chrono::milliseconds(interval),
                [state]() {
                    return !state->running.load();
                });
            if (stopped || !state->running.load()) {
                break;
            }

            state->timeElapsed += interval;
            finished = state->millisInFuture != 0 && state->timeElapsed >= state->millisInFuture;
            if (finished) {
                finishCallback = state->finishCallback;
            } else {
                tickCallback = state->tickCallback;
            }
        }

        if (finished) {
            if (finishCallback) {
                finishCallback();
            }
            state->running.store(false);
            break;
        }
        if (tickCallback) {
            tickCallback(interval);
        }
    }
}

} // namespace IotcManagement
} // namespace OHOS
