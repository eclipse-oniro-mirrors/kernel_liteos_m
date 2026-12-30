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
#include "iot_connect_db.h"
#include "kv_storage.h"
#include "iot_deviceInfo_table.h"

namespace OHOS {
namespace IotcManagement {

IotConnectDB::IotConnectDB()
{
    std::shared_ptr<IStorageBase> rdbImpl = std::make_shared<KvStorage<IotDeviceInfoTable>>();
    RegisterStorage(DeviceInfoTable::TABLE_NAME, rdbImpl);
}

void IotConnectDB::RegisterStorage(const std::string& tableName, std::shared_ptr<IStorageBase> storage)
{
    std::lock_guard<std::mutex> lock(mapMtx_);
    storageMap_[tableName] = storage;
}

std::shared_ptr<IDbEntity> IotConnectDB::QueryByKey(const IDbEntity& dbEntity)
{
    std::lock_guard<std::mutex> lock(mapMtx_);
    auto it = storageMap_.find(dbEntity.GetTableName());
    if (it == storageMap_.end()) return nullptr;
    return it->second->QueryByKey(dbEntity.GetKeyValue());
}

std::vector<std::shared_ptr<IDbEntity>> IotConnectDB::QueryAll(const IDbEntity& dbEntity)
{
    std::lock_guard<std::mutex> lock(mapMtx_);
    std::vector<std::shared_ptr<IDbEntity>> empty;
    auto it = storageMap_.find(dbEntity.GetTableName());
    if (it == storageMap_.end()) return empty;
    return it->second->QueryAll();
}

int32_t IotConnectDB::UpdateByKey(const IDbEntity& dbEntity)
{
    std::lock_guard<std::mutex> lock(mapMtx_);
    auto it = storageMap_.find(dbEntity.GetTableName());
    if (it == storageMap_.end()) return -1;
    return it->second->UpdateByKey(dbEntity);
}

int32_t IotConnectDB::Clear(const IDbEntity& dbEntity)
{
    std::lock_guard<std::mutex> lock(mapMtx_);
    auto it = storageMap_.find(dbEntity.GetTableName());
    if (it == storageMap_.end()) return -1;
    return it->second->Clear(dbEntity.GetTableName());
}

int32_t IotConnectDB::DeleteByKey(const IDbEntity& dbEntity)
{
    std::lock_guard<std::mutex> lock(mapMtx_);
    auto it = storageMap_.find(dbEntity.GetTableName());
    if (it == storageMap_.end()) return -1;
    return it->second->DeleteByKey(dbEntity.GetKeyValue());
}

} // IotcManagement
} // OHOS