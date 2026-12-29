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

#ifndef TASK_TIMER_H
#define TASK_TIMER_H

#include <memory>
#include <thread>
#include <atomic>
#include <chrono>
#include <string>
#include <condition_variable>
#include <mutex>

namespace OHOS {
namespace IotcManagement {

class TaskBase;
class CommonUtil;

class TimerTask {
public:
    TimerTask(std::weak_ptr<TaskBase> delegate, uint16_t messageCode, const std::string& message,
              uint32_t maxCount, uint32_t periodMs);

    ~TimerTask();

    void Start();
    void Stop();

private:
    struct TimerState;

    static void RunLoop(const std::shared_ptr<TimerState>& state);

private:
    std::shared_ptr<TimerState> state_;
    std::thread workThread_;
    std::mutex threadMutex_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // TASK_TIMER_H
