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

#include "confirm_params.h"

namespace OHOS {
namespace IotcManagement {

ConfirmParams::ConfirmParams()
    : confirmation_(INVALID_NUMBER), pin_(CommonConstants::INVALID_STRING), keyLength_(INVALID_NUMBER)
{
}

ConfirmParams::ConfirmParams(int32_t confirmation, const std::string& pin, int32_t keyLength)
    : confirmation_(confirmation), pin_(pin), keyLength_(keyLength)
{
}

int32_t ConfirmParams::GetKeyLength() const
{
    return keyLength_;
}

void ConfirmParams::SetKeyLength(int32_t keyLength)
{
    keyLength_ = keyLength;
}

std::string ConfirmParams::GetPin() const
{
    return pin_;
}

void ConfirmParams::SetPin(const std::string& pin)
{
    pin_ = pin;
}

int32_t ConfirmParams::GetConfirmation() const
{
    return confirmation_;
}

void ConfirmParams::SetConfirmation(int32_t confirmation)
{
    confirmation_ = confirmation;
}

} // namespace IotcManagement
} // namespace OHOS