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
#include "rdb_storage.h"
#include "iot_deviceInfo_table.h"

namespace OHOS {
namespace IotcManagement {

template<typename T>
std::shared_ptr<T> RdbStorage<T>::QueryTargetByKey(const std::string& key)
{
    (void)key;
    return nullptr;
}

template<typename T>
std::vector<std::shared_ptr<T>> RdbStorage<T>::QueryTargetAll()
{
    std::vector<std::shared_ptr<T>> emptyList;
    return emptyList;
}

template<typename T>
int32_t RdbStorage<T>::UpdateTargetByKey(const T& data)
{
    (void)data;
    return -1;
}

template<typename T>
std::shared_ptr<IDbEntity> RdbStorage<T>::QueryByKey(const std::string& key)
{
    return QueryTargetByKey(key);
}

template<typename T>
std::vector<std::shared_ptr<IDbEntity>> RdbStorage<T>::QueryAll()
{
    std::vector<std::shared_ptr<IDbEntity>> res;
    auto targetList = QueryTargetAll();
    for (auto& item : targetList)
    {
        res.push_back(item);
    }
    return res;
}

template<typename T>
int32_t RdbStorage<T>::UpdateByKey(const IDbEntity& data)
{
    const T* target = dynamic_cast<const T*>(&data);
    if (target == nullptr)
    {
        return -1;
    }
    return UpdateTargetByKey(*target);
}

template<typename T>
int32_t RdbStorage<T>::Clear(const std::string& tableName)
{
    (void)tableName;
    return -1;
}

template<typename T>
int32_t RdbStorage<T>::DeleteByKey(const std::string& key)
{
    (void)key;
    return -1;
}

template class RdbStorage<IotDeviceInfoTable>;

} // IotcManagement
} // OHOS