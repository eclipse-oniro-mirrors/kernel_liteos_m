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
#ifndef KV_STORAGE_H
#define KV_STORAGE_H

#include "storage_base.h"
#include "iotc_kv.h"
#include <string>
#include <memory>

namespace OHOS {
namespace IotcManagement {

template<typename T>
class KvStorage : public IStorageBase
{
public:
    KvStorage();
    std::shared_ptr<IDbEntity> QueryByKey(const std::string& key) override;
    std::vector<std::shared_ptr<IDbEntity>> QueryAll() override;
    int32_t UpdateByKey(const IDbEntity& data) override;
    int32_t Clear(const std::string& group) override;
    int32_t DeleteByKey(const std::string& key) override;

private:
    std::shared_ptr<T> QueryTargetByKey(const std::string& key);
    std::vector<std::shared_ptr<T>> QueryTargetAll();
    int32_t UpdateTargetByKey(const T& data);
    void InitKvStore();

    std::unique_ptr<IotcKvStore> iotcKvStore_;
};

} // IotcManagement
} // OHOS

#endif