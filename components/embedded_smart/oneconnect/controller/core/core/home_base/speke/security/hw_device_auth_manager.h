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

#ifndef HW_DEVICE_AUTH_MANAGER_H
#define HW_DEVICE_AUTH_MANAGER_H

#include <string>
#include <memory>
#include <mutex>
#include "operation_parameter.h"
#include "return_code.h"

namespace OHOS {
namespace IotcManagement {

class HwDeviceAuthManager {
public:
    static HwDeviceAuthManager& GetInstance();

    int32_t GetSessionKeyWithPin(std::shared_ptr<OperationParameter> operationParams,
        const std::string& pinCode, int32_t keyLength);

    int32_t ProcessReceivedData(std::shared_ptr<OperationParameter> operationParams,
        const std::string& receivedData);

    int32_t CancelRequest(const std::string& sessionId);

private:
    HwDeviceAuthManager();
    ~HwDeviceAuthManager();

    bool CheckParamsValidity(std::shared_ptr<OperationParameter> operationParams) const;

    static constexpr uint32_t MAX_AUTH_ID_LEN = 64;

    static std::mutex mutex_;
    static HwDeviceAuthManager* instance_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // HW_DEVICE_AUTH_MANAGER_H