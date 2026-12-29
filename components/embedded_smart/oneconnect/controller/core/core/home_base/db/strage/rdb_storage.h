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
#ifndef RDB_STORAGE_H
#define RDB_STORAGE_H

#include "storage_base.h"

namespace OHOS {
namespace IotcManagement {

template<typename T>
class RdbStorage : public IStorageBase
{
public:
    RdbStorage() = default;

    // 实现顶层无模板虚接口，统一对外多态
    std::shared_ptr<IDbEntity> QueryByKey(const std::string& key) override;
    std::vector<std::shared_ptr<IDbEntity>> QueryAll() override;
    int32_t UpdateByKey(const IDbEntity& data) override;
    int32_t Clear(const std::string& tableName) override;
    int32_t DeleteByKey(const std::string& key) override;

private:
    // 私有模板专属接口，直接返回泛型T
    std::shared_ptr<T> QueryTargetByKey(const std::string& key);
    std::vector<std::shared_ptr<T>> QueryTargetAll();
    int32_t UpdateTargetByKey(const T& data);
};

} // IotcManagement
} // OHOS
#endif