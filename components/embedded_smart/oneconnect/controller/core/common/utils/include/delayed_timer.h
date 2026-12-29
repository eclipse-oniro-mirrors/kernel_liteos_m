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

#ifndef TIMER_UTIL_H
#define TIMER_UTIL_H

#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <functional>
#include <cstdint>
#include <memory>

namespace OHOS {
namespace IotcManagement {

class DelayedTimer {
public:
    explicit DelayedTimer(uint32_t timeoutDelay, std::function<void()> callback);
    ~DelayedTimer();

    void Start();
    void Stop();
    bool IsRunning() const;

private:
    static void TimerCallback(DelayedTimer* timer, uint64_t generation);

    void StopWorker();

    uint32_t timeoutDelay_;
    std::function<void()> callback_;
    std::unique_ptr<std::thread> timerThread_;
    std::atomic<bool> running_ {false};
    std::atomic<uint64_t> generation_ {0};
    std::atomic<uint64_t> commandVersion_ {0};
    std::mutex mutex_;
    std::mutex startMutex_;
    std::mutex threadMutex_;
    std::condition_variable cv_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // TIMER_UTIL_H
