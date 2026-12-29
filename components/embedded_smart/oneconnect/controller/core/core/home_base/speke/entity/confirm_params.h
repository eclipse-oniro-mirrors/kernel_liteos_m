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

#ifndef CONFIRM_PARAMS_H
#define CONFIRM_PARAMS_H

#include <string>
#include <cstdint>
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

class ConfirmParams {
public:
    static constexpr int32_t INVALID_NUMBER = -1;

    ConfirmParams();
    ConfirmParams(int32_t confirmation, const std::string& pin, int32_t keyLength);

    int32_t GetKeyLength() const;
    void SetKeyLength(int32_t keyLength);

    std::string GetPin() const;
    void SetPin(const std::string& pin);

    int32_t GetConfirmation() const;
    void SetConfirmation(int32_t confirmation);

private:
    int32_t confirmation_;
    std::string pin_;
    int32_t keyLength_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // CONFIRM_PARAMS_H