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
#include "kv_storage.h"
#include "iot_deviceInfo_table.h"
#include "iotc_log.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

template<typename T>
KvStorage<T>::KvStorage()
{
   InitKvStore();
}

template<typename T>
void KvStorage<T>::InitKvStore()
{
   iotcKvStore_ = std::unique_ptr<IotcKvStore>(new IotcKvStore());
   if (!iotcKvStore_) {
        IOTC_LOGI("InitKvStore error");
        return;
   }
   T obj;
   int32_t ret = iotcKvStore_->Init(obj.GetTableName());
   IOTC_LOGI("InitKvStore ret %{public}d", ret);
}

template<typename T>
std::shared_ptr<T> KvStorage<T>::QueryTargetByKey(const std::string& key)
{
    if (!iotcKvStore_) {
        IOTC_LOGI("kv store is nullptr");
        return nullptr;
    }
    std::string buf = "";
    int32_t ret = iotcKvStore_->GetValue(key, buf);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("QueryTargetByKey ret %{public}d", ret);
        return nullptr;
    }

    std::shared_ptr<T> obj = std::make_shared<T>();
    bool isDeserialized = obj->Deserialize(buf);
    return isDeserialized ? obj : nullptr;
}

template<typename T>
std::vector<std::shared_ptr<T>> KvStorage<T>::QueryTargetAll()
{
    std::vector<std::shared_ptr<T>> list;
    if (!iotcKvStore_) {
        IOTC_LOGI("kv store is nullptr");
        return list;
    }

    std::vector<std::string> keys;
    int32_t ret = iotcKvStore_->GetAllKeys(keys);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("GetAllKeys ret %{public}d", ret);
        return list;
    }

    for (const auto& key : keys) {
        auto obj = QueryTargetByKey(key);
        if (obj) {
            list.push_back(obj);
        }
    }
    return list;
}

template<typename T>
int32_t KvStorage<T>::UpdateTargetByKey(const T& data)
{
    if (!iotcKvStore_) {
        IOTC_LOGI("kv store is nullptr");
        return CommonConstants::COMMON_FAILED;
    }
    std::string buf = data.Serialize();
    int32_t ret = iotcKvStore_->SetValue(data.GetKeyValue(), buf);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("UpdateTargetByKey ret %{public}d", ret);
        return ret;
    }
    return CommonConstants::COMMON_SUCCESS;
}

// 实现顶层IStorageBase虚接口
template<typename T>
std::shared_ptr<IDbEntity> KvStorage<T>::QueryByKey(const std::string& key)
{
    return QueryTargetByKey(key);
}

template<typename T>
std::vector<std::shared_ptr<IDbEntity>> KvStorage<T>::QueryAll()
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
int32_t KvStorage<T>::UpdateByKey(const IDbEntity& data)
{
    const T* target = dynamic_cast<const T*>(&data);
    if (target == nullptr)
    {
        return CommonConstants::COMMON_FAILED;
    }
    return UpdateTargetByKey(*target);
}

template<typename T>
int32_t KvStorage<T>::Clear(const std::string& group)
{
    (void)group;
    if (!iotcKvStore_) {
        IOTC_LOGI("kv store is nullptr");
        return CommonConstants::COMMON_FAILED;
    }
    return iotcKvStore_->Clean();
}

template<typename T>
int32_t KvStorage<T>::DeleteByKey(const std::string& key)
{
    if (!iotcKvStore_) {
        IOTC_LOGI("kv store is nullptr");
        return CommonConstants::COMMON_FAILED;
    }
    int32_t ret = iotcKvStore_->DelValue(key);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("DeleteByKey ret %{public}d", ret);
        return ret;
    }
    return CommonConstants::COMMON_SUCCESS;
}

// 显式实例化业务实体
template class KvStorage<IotDeviceInfoTable>;

} // IotcManagement
} // OHOS
