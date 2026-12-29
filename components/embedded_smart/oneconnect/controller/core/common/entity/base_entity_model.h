/*
 * Copyright (c) 2025-2025 Huawei Device Co., Ltd.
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

#ifndef BASE_ENTITY_MODEL_H
#define BASE_ENTITY_MODEL_H

#include <cstdint>
#include <string>

namespace OHOS {
namespace IotcManagement {

class BaseEntityModel {
public:
    /**
     * 错误码
     */
    int32_t errorCode;

    /**
     * 向上层传递数据
     */
    std::string responseData;

    BaseEntityModel()
        : errorCode(-1), responseData("")
    {
    }
};

} // namespace IotcManagement
} // namespace OHOS

#endif // BASE_ENTITY_MODEL_H
