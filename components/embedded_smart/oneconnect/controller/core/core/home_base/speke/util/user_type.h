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

#ifndef USER_TYPE_H
#define USER_TYPE_H

#include <cstdint>

namespace OHOS {
namespace IotcManagement {

class UserType {
public:
    enum class Type : int32_t {
        ACCESSORY  = 0,  // 设备
        CONTROLLER = 1   // 控制方，比如App
    };

    static bool ValidUserType(int32_t userType)
    {
        // 范围校验：枚举连续从0开始，直接判断区间
        return userType >= static_cast<int32_t>(Type::ACCESSORY) &&
               userType <= static_cast<int32_t>(Type::CONTROLLER);
    }
};

} // namespace IotcManagement
} // namespace OHOS

#endif // USER_TYPE_H