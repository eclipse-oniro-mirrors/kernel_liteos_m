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

#include "speke_task_status.h"
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {

SpekeTaskStatus::SpekeTaskStatus(bool isClient)
    : StatusBase(isClient)
{
    if (!isClient) {
        mStatus_ = SPEKE_WAIT_REQUEST;
    }
}

void SpekeTaskStatus::NextStatus()
{
    IOTC_LOGI("SpekeTaskStatus::NextStatus old status = %{public}d", mStatus_);
    switch (mStatus_) {
        case INITIAL:
            if (IsClient()) {
                mStatus_ = SPEKE_WAIT_RESPONSE;
            } else {
                mStatus_ = SPEKE_WAIT_REQUEST;
            }
            break;
        case SPEKE_WAIT_REQUEST:
            mStatus_ = SPEKE_WAIT_CLIENT_CONFIRM;
            break;
        case SPEKE_WAIT_RESPONSE:
            mStatus_ = SPEKE_WAIT_SERVER_CONFIRM;
            break;
        case SPEKE_WAIT_SERVER_CONFIRM:
        case SPEKE_WAIT_CLIENT_CONFIRM:
            mStatus_ = FINISH;
            break;
        default:
            break;
    }
    IOTC_LOGI("SpekeTaskStatus::NextStatus current status = %{public}d", mStatus_);
}

} // namespace IotcManagement
} // namespace OHOS