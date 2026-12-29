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

#ifndef AUTH_KEY_AGREE_REQUEST_H
#define AUTH_KEY_AGREE_REQUEST_H

#include <memory>
#include "request_base.h"
#include "speke_task.h"
#include "confirm_params.h"

namespace OHOS {
namespace IotcManagement {

class AuthKeyAgreeRequest : public RequestBase {
public:
    AuthKeyAgreeRequest(std::shared_ptr<OperationParameter> operationParams, bool isClient,
        const ConfirmParams& confirmParams);
    void Init();

private:
    std::shared_ptr<OperationParameter> operationParams_;
    std::shared_ptr<SpekeTask> pakeTask_;
    std::string pin_;
    int32_t keyLength_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // AUTH_KEY_AGREE_REQUEST_H
