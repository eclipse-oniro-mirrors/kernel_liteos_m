/*
 * Copyright (c) 2025-2025 Huawei Device Co., Ltd.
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

#ifndef SPEKE_CALLBACK_H
#define SPEKE_CALLBACK_H

#include <cstdint>
#include <string>
#include <functional>

namespace OHOS {
namespace IotcManagement {

class ResultCallback {
public:
    virtual ~ResultCallback() = default;

    /**
     * 成功函数
     *
     * @param result 响应码
     * @param object 响应数据
     */
    virtual void OnSuccess(int32_t result, const std::string& object) = 0;

    /**
     * 失败函数
     *
     * @param errorCode 错误码
     */
    virtual void OnFailure(int32_t errorCode) = 0;
};

struct SpekeResultCallbackImpl : public ResultCallback {
    std::function<void(int32_t, const std::string&)> onSuccess;
    std::function<void(int32_t)> onFailure;

    void OnSuccess(int32_t result, const std::string& object) override {
        if (onSuccess) {
            onSuccess(result, object);
        }
    }

    void OnFailure(int32_t errorCode) override {
        if (onFailure) {
            onFailure(errorCode);
        }
    }
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SPEKE_CALLBACK_H