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

#ifndef INTERVAL_TIMER_H
#define INTERVAL_TIMER_H

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <atomic>
#include <thread>
#include <condition_variable>
#include <chrono>

namespace OHOS {
namespace IotcManagement {

using IntervalId = int32_t;
constexpr IntervalId INVALID_TIMER_ID = -1;

class TimerInfo {
public:
    uint32_t intervalMs;
    bool isOnce; // true=一次性timeout，false=循环interval
    std::atomic<bool> running;
    std::function<void()> callback;
    std::condition_variable cv;
    std::mutex cvMtx;

    TimerInfo(uint32_t ms, bool once, std::function<void()> cb)
        : intervalMs(ms), isOnce(once), running(true), callback(std::move(cb)) {}
};

class IntervalTimer {
public:
    IntervalTimer() = default;
    ~IntervalTimer();

    // 循环定时器，间隔intervalMs重复执行
    IntervalId SetInterval(uint32_t intervalMs, std::function<void()> callback);
    // 一次性延时定时器，intervalMs后执行一次自动销毁
    IntervalId SetTimeout(uint32_t intervalMs, std::function<void()> callback);
    // 销毁指定定时器
    void ClearTimer(IntervalId timerId);
    // 清空所有定时器
    void ClearAll();

private:
    void TimerLoop(std::shared_ptr<TimerInfo> info, IntervalId id);

    std::mutex mutex_;
    std::atomic<IntervalId> nextId_{0};
    std::map<IntervalId, std::shared_ptr<TimerInfo>> timerMap_;
};

// 全局单例对外接口
IntervalId SetIntervalTimer(uint32_t intervalMs, std::function<void()> callback);
void ClearIntervalTimer(IntervalId intervalId);
IntervalId SetTimeoutTimer(uint32_t delayMs, std::function<void()> callback);
void ClearTimeoutTimer(IntervalId timerId);

} // namespace IotcManagement
} // namespace OHOS

#endif // INTERVAL_TIMER_H