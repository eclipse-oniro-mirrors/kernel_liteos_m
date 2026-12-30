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

#ifndef TASK_FEEDBACK_H
#define TASK_FEEDBACK_H

#include <string>
#include <vector>
#include <functional>

namespace OHOS {
namespace IotcManagement {

class TaskFeedback {
public:
    virtual ~TaskFeedback() = default;

    virtual void OnTaskHalted(int32_t operationResult) = 0;

    virtual void OnTaskFinished(int32_t operationResult, const std::vector<uint8_t>& returnData) = 0;

    virtual bool OnDataTransmit(const std::string& sessionId, const std::vector<uint8_t>& data) = 0;
};

struct TaskFeedbackImpl : public TaskFeedback {
    std::function<void(int32_t)> onTaskHalted;
    std::function<void(int32_t, const std::vector<uint8_t>&)> onTaskFinished;
    std::function<bool(const std::string&, const std::vector<uint8_t>&)> onDataTransmit;

    void OnTaskHalted(int32_t operationResult) {
        if (onTaskHalted) {
            onTaskHalted(operationResult);
        }
    }

    void OnTaskFinished(int32_t operationResult, const std::vector<uint8_t>& returnData) {
        if (onTaskFinished) {
            onTaskFinished(operationResult, returnData);
        }
    }

    bool OnDataTransmit(const std::string& sessionId, const std::vector<uint8_t>& data) {
        if (onDataTransmit) {
            return onDataTransmit(sessionId, data);
        }
        return false;
    }
};

} // namespace IotcManagement
} // namespace OHOS

#endif // TASK_FEEDBACK_H