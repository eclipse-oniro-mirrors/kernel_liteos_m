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

#include "interval_timer.h"
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {

IntervalTimer::~IntervalTimer()
{
    ClearAll();
}

IntervalId IntervalTimer::SetInterval(uint32_t intervalMs, std::function<void()> callback)
{
    if (!callback) {
        IOTC_LOGE("SetInterval callback empty");
        return INVALID_TIMER_ID;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    IntervalId id = nextId_.fetch_add(1);
    auto info = std::make_shared<TimerInfo>(intervalMs, false, std::move(callback));
    timerMap_[id] = info;
    std::thread(&IntervalTimer::TimerLoop, this, info, id).detach();
    IOTC_LOGI("SetInterval create id=%{public}d, interval=%{public}ums", id, intervalMs);
    return id;
}

IntervalId IntervalTimer::SetTimeout(uint32_t delayMs, std::function<void()> callback)
{
    if (!callback) {
        IOTC_LOGE("SetTimeout callback empty");
        return INVALID_TIMER_ID;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    IntervalId id = nextId_.fetch_add(1);
    auto info = std::make_shared<TimerInfo>(delayMs, true, std::move(callback));
    timerMap_[id] = info;
    std::thread(&IntervalTimer::TimerLoop, this, info, id).detach();
    IOTC_LOGI("SetTimeout create id=%{public}d, delay=%{public}ums", id, delayMs);
    return id;
}

void IntervalTimer::ClearTimer(IntervalId timerId)
{
    std::shared_ptr<TimerInfo> targetInfo;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = timerMap_.find(timerId);
        if (it == timerMap_.end()) {
            IOTC_LOGW("ClearTimer id=%{public}d not exist", timerId);
            return;
        }
        targetInfo = it->second;
        timerMap_.erase(it);
    }
    // 唤醒线程退出循环
    targetInfo->running = false;
    targetInfo->cv.notify_one();
    IOTC_LOGI("ClearTimer id=%{public}d success", timerId);
}

void IntervalTimer::ClearAll()
{
    std::vector<std::shared_ptr<TimerInfo>> infoList;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& pair : timerMap_) {
            infoList.push_back(pair.second);
        }
        timerMap_.clear();
    }
    for (auto& info : infoList) {
        info->running = false;
        info->cv.notify_one();
    }
    IOTC_LOGI("IntervalTimer ClearAll done");
}

void IntervalTimer::TimerLoop(std::shared_ptr<TimerInfo> info, IntervalId id)
{
    while (info->running.load()) {
        std::unique_lock<std::mutex> cvLock(info->cvMtx);
        // 带唤醒的定时等待，Clear可立刻唤醒
        const bool cancelled = info->cv.wait_for(cvLock, std::chrono::milliseconds(info->intervalMs),
            [&info]() { return !info->running.load(); });
        if (!info->running.load()) {
            break;
        }
        if (!cancelled && info->callback) {
            try {
                info->callback();
            } catch (...) {
                IOTC_LOGE("TimerLoop id=%{public}d callback throw exception", id);
            }
        }
        // 一次性定时器执行一次直接退出
        if (info->isOnce) {
            std::lock_guard<std::mutex> lock(mutex_);
            timerMap_.erase(id);
            break;
        }
    }
}

namespace {
IntervalTimer& GetGlobalIntervalTimer()
{
    static IntervalTimer instance;
    return instance;
}
}

IntervalId SetIntervalTimer(uint32_t intervalMs, std::function<void()> callback)
{
    return GetGlobalIntervalTimer().SetInterval(intervalMs, std::move(callback));
}

void ClearIntervalTimer(IntervalId intervalId)
{
    GetGlobalIntervalTimer().ClearTimer(intervalId);
}

IntervalId SetTimeoutTimer(uint32_t delayMs, std::function<void()> callback)
{
    return GetGlobalIntervalTimer().SetTimeout(delayMs, std::move(callback));
}

void ClearTimeoutTimer(IntervalId timerId)
{
    GetGlobalIntervalTimer().ClearTimer(timerId);
}

} // namespace IotcManagement
} // namespace OHOS