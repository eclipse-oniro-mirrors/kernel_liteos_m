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

#ifndef IOTC_INNER_CALLBACK_H
#define IOTC_INNER_CALLBACK_H

#include <string>
#include <functional>
#include "base_entity_model.h"
namespace OHOS {
namespace IotcManagement {

class TransferResponseCallback {
public:
    virtual ~TransferResponseCallback() = default;
    virtual void OnResponse(const std::string& response) = 0;
    virtual void OnFailure(int32_t errorCode) = 0;
};

struct TransferResponseCallbackImpl : public TransferResponseCallback {
    std::function<void(const std::string&)> onResponse;
    std::function<void(int32_t)> onFailure;

    void OnResponse(const std::string& response) override {
        if (onResponse) {
            onResponse(response);
        }
    }

    void OnFailure(int32_t errorCode) override {
        if (onFailure) {
            onFailure(errorCode);
        }
    }
};

class EntityResponseCallback {
public:
    virtual ~EntityResponseCallback() = default;
    virtual void OnResponse(BaseEntityModel* response) = 0;
};

struct EntityResponseCallbackImpl : public EntityResponseCallback {
    std::function<void(BaseEntityModel*)> onResponse;

    void OnResponse(BaseEntityModel* response) override {
        if (onResponse) {
            onResponse(response);
        }
    }
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_INNER_CALLBACK_H
