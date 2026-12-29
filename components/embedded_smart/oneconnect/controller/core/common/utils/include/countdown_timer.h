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

#ifndef COUNTDOWN_TIMER_H
#define COUNTDOWN_TIMER_H

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <condition_variable>

namespace OHOS {
namespace IotcManagement {

class CountDownTimer : public std::enable_shared_from_this<CountDownTimer> {
public:
    CountDownTimer();
    ~CountDownTimer();

    static std::shared_ptr<CountDownTimer> Build(uint32_t millisInFuture = 0, uint32_t countDownInterval = 1000);

    std::shared_ptr<CountDownTimer> Start();
    void Cancel();

    std::shared_ptr<CountDownTimer> OnTick(std::function<void(uint32_t interval)> onTick);
    std::shared_ptr<CountDownTimer> OnFinish(std::function<void()> onFinish);

private:
    struct TimerState;

    static void TimerLoop(const std::shared_ptr<TimerState>& state);

    std::shared_ptr<TimerState> state_;
    std::thread timerThread_;
    std::mutex threadMutex_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // COUNTDOWN_TIMER_H
