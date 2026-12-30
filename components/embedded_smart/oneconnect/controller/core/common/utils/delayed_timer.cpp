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

#include "delayed_timer.h"

#include <chrono>
#include <utility>

namespace OHOS {
namespace IotcManagement {

DelayedTimer::DelayedTimer(uint32_t timeoutDelay, std::function<void()> callback)
    : timeoutDelay_(timeoutDelay), callback_(std::move(callback)), timerThread_(nullptr)
{
}

DelayedTimer::~DelayedTimer()
{
    Stop();
}

void DelayedTimer::Start()
{
    const uint64_t commandVersion = commandVersion_.fetch_add(1) + 1;
    StopWorker();

    std::lock_guard<std::mutex> startLock(startMutex_);
    if (commandVersion_.load() != commandVersion) {
        return;
    }

    uint64_t generation;
    {
        std::lock_guard<std::mutex> threadLock(threadMutex_);
        {
            std::lock_guard<std::mutex> stateLock(mutex_);
            generation = generation_.fetch_add(1) + 1;
            running_ = true;
        }
        timerThread_ = std::make_unique<std::thread>(&DelayedTimer::TimerCallback, this, generation);
    }
}

void DelayedTimer::Stop()
{
    commandVersion_.fetch_add(1);
    StopWorker();
}

void DelayedTimer::StopWorker()
{
    std::unique_ptr<std::thread> thread;
    {
        std::lock_guard<std::mutex> threadLock(threadMutex_);
        std::lock_guard<std::mutex> stateLock(mutex_);
        generation_.fetch_add(1);
        running_ = false;
        if (timerThread_) {
            thread = std::move(timerThread_);
        }
    }
    cv_.notify_all();
    if (thread && thread->joinable()) {
        if (thread->get_id() == std::this_thread::get_id()) {
            thread->detach();
        } else {
            thread->join();
        }
    }
}

bool DelayedTimer::IsRunning() const
{
    return running_.load();
}

void DelayedTimer::TimerCallback(DelayedTimer* timer, uint64_t generation)
{
    if (timer == nullptr) {
        return;
    }

    std::function<void()> callback;
    {
        std::unique_lock<std::mutex> lock(timer->mutex_);
        const bool cancelled = timer->cv_.wait_for(lock, std::chrono::milliseconds(timer->timeoutDelay_),
            [timer, generation]() {
                return !timer->running_.load() || timer->generation_.load() != generation;
            });
        if (cancelled || !timer->running_.load() || timer->generation_.load() != generation) {
            return;
        }
        timer->running_ = false;
        callback = timer->callback_;
    }
    if (callback) {
        callback();
    }
}

} // namespace IotcManagement
} // namespace OHOS
