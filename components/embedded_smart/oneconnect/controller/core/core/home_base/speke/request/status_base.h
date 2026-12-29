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

#ifndef STATUS_BASE_H
#define STATUS_BASE_H

#include <cstdint>

namespace OHOS {
namespace IotcManagement {

class StatusBase {
public:
    virtual ~StatusBase() = default;

    virtual void NextStatus() = 0;

    void Halt();

    bool IsTaskStatusMatch(uint16_t messageCode);

    bool IsFinished() const;

    bool IsCanceled() const;

    uint16_t GetStatus() const;

    bool IsClient() const;

protected:
    static constexpr uint16_t INITIAL = 0x0000;
    static constexpr uint16_t BUSY = 0xFF00;
    static constexpr uint16_t ERROR = 0xF00F;
    static constexpr uint16_t HALT = 0x00FF;
    static constexpr uint16_t FINISH = 0xFFFF;

    StatusBase(bool isClient);

    uint16_t mStatus_;
    bool mIsClient_;
    uint16_t stateMask_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // STATUS_BASE_H