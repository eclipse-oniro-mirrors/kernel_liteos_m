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

#ifndef MESSAGE_CONFIG_CPP
#define MESSAGE_CONFIG_CPP

#include "message_config.h"

namespace OHOS {
namespace IotcManagement {

MessageConfig::MessageConfig()
    : pakeResendMaxCount_(DEFAULT_SPEKE_RESEND_MAX_COUNT), pakePeriod_(DEFAULT_SPEKE_RESEND_PERIOD)
{
}

uint32_t MessageConfig::GetSpekeResendMaxCount() const
{
    return pakeResendMaxCount_;
}

void MessageConfig::SetSpekeResendMaxCount(uint32_t pakeResendMaxCount)
{
    if (pakeResendMaxCount < 0) {
        pakeResendMaxCount_ = DEFAULT_SPEKE_RESEND_MAX_COUNT;
    } else {
        pakeResendMaxCount_ = pakeResendMaxCount;
    }
}

uint32_t MessageConfig::GetSpekePeriod() const
{
    return pakePeriod_;
}

void MessageConfig::SetSpekePeriod(uint32_t pakePeriod)
{
    if (pakePeriod <= 0) {
        pakePeriod_ = DEFAULT_SPEKE_RESEND_PERIOD;
    } else {
        pakePeriod_ = pakePeriod;
    }
}

} // namespace IotcManagement
} // namespace OHOS
#endif // MESSAGE_CONFIG_CPP
