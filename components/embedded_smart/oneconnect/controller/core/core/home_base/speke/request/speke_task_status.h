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

#ifndef SPEKE_TASK_STATUS_H
#define SPEKE_TASK_STATUS_H

#include "status_base.h"

namespace OHOS {
namespace IotcManagement {

class SpekeTaskStatus : public StatusBase {
public:
    explicit SpekeTaskStatus(bool isClient);

    void NextStatus() override;

private:
    static constexpr uint16_t SPEKE_WAIT_REQUEST = 0x0001;
    static constexpr uint16_t SPEKE_WAIT_CLIENT_CONFIRM = 0x0002;
    static constexpr uint16_t SPEKE_WAIT_RESPONSE = 0x8001;
    static constexpr uint16_t SPEKE_WAIT_SERVER_CONFIRM = 0x8002;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SPEKE_TASK_STATUS_H