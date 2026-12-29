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

#include "status_base.h"
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {

StatusBase::StatusBase(bool isClient)
    : mStatus_(INITIAL), mIsClient_(isClient), stateMask_(0xFFFF)
{
}

void StatusBase::Halt()
{
    mStatus_ = HALT;
}

bool StatusBase::IsTaskStatusMatch(uint16_t messageCode)
{
    IOTC_LOGI("StatusBase::IsTaskStatusMatch code: %{public}d, status: %{public}d", messageCode, mStatus_);
    return messageCode == (mStatus_ & stateMask_);
}

bool StatusBase::IsFinished() const
{
    return mStatus_ == FINISH;
}

bool StatusBase::IsCanceled() const
{
    return mStatus_ == HALT;
}

uint16_t StatusBase::GetStatus() const
{
    return mStatus_;
}

bool StatusBase::IsClient() const
{
    return mIsClient_;
}

} // namespace IotcManagement
} // namespace OHOS