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

#include "iot_device_info_cache.h"
#include "iot_device_info_manager.h"
#include "iot_coap_session_entity.h"
#include "iotc_log.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

IotDeviceInfoCache& IotDeviceInfoCache::GetInstance()
{
    static IotDeviceInfoCache instance;
    return instance;
}

std::shared_ptr<IotDeviceInfoTable> IotDeviceInfoCache::GetIotDeviceInfo(const std::string& deviceId)
{
    if (deviceId.empty()) {
        IOTC_LOGW("IotDeviceInfoCache::GetIotDeviceInfo deviceId is empty");
        return nullptr;
    }

    auto it = deviceInfoMap_.find(deviceId);
    if (it != deviceInfoMap_.end()) {
        return it->second;
    }

    auto dbResult = IotDeviceInfoManager::GetIotDeviceInfoFromDB(deviceId);
    if (!dbResult) {
        IOTC_LOGW("IotDeviceInfoCache::GetIotDeviceInfo db result is null");
        return nullptr;
    }

    deviceInfoMap_[deviceId] = dbResult;
    return dbResult;
}

bool IotDeviceInfoCache::UpdateDeviceInfo(const IotDeviceInfoTable& infoTable)
{
    if (infoTable.GetKeyValue().empty()) {
        IOTC_LOGW("IotDeviceInfoCache::UpdateDeviceInfo param is invalid");
        return false;
    }

    int32_t ret = IotDeviceInfoManager::UpdateDeviceInfo(infoTable);
    IOTC_LOGI("IotDeviceInfoCache::UpdateDeviceInfo ret: %{public}d", ret);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("IotDeviceInfoCache::UpdateDeviceInfo persist failed; keep existing cache entry");
        return false;
    }

    auto newInfo = std::make_shared<IotDeviceInfoTable>();
    newInfo->SetDeviceId(infoTable.GetDeviceId());
    newInfo->SetIotCoapSessionEntity(infoTable.GetIotCoapSessionEntity());
    deviceInfoMap_[infoTable.GetDeviceId()] = newInfo;
    return true;
}

bool IotDeviceInfoCache::DeleteDeviceInfo(const std::string& deviceId)
{
    if (deviceId.empty()) {
        IOTC_LOGW("IotDeviceInfoCache::DeleteDeviceInfo deviceId is empty");
        return false;
    }

    deviceInfoMap_.erase(deviceId);
    IotDeviceInfoManager::DeleteAuthCode(deviceId);
    return true;
}

bool IotDeviceInfoCache::RemoveDeviceCache(const std::string& deviceId)
{
    if (deviceId.empty()) {
        IOTC_LOGW("IotDeviceInfoCache::RemoveDeviceCache deviceId is empty");
        return false;
    }

    deviceInfoMap_.erase(deviceId);
    return true;
}

bool IotDeviceInfoCache::InvalidateCoapSession(const std::string& deviceId)
{
    auto table = GetIotDeviceInfo(deviceId);
    if (!table || !table->GetIotCoapSessionEntity()) {
        IOTC_LOGW("IotDeviceInfoCache::InvalidateCoapSession session is unavailable");
        return false;
    }

    auto invalidSession = std::make_shared<IotCoapSessionEntity>();
    invalidSession->InitSerializedData(table->GetIotCoapSessionEntity());
    invalidSession->SetSessionId("");
    invalidSession->SetSessionCreateTime(0);

    IotDeviceInfoTable invalidTable;
    invalidTable.SetDeviceId(deviceId);
    invalidTable.SetIotCoapSessionEntity(invalidSession);
    return UpdateDeviceInfo(invalidTable);
}

void IotDeviceInfoCache::ClearExpirationSession()
{
    auto devices = IotDeviceInfoManager::QueryAllDevice();
    for (const auto& device : devices) {
        if (!device) {
            continue;
        }
        auto session = device->GetIotCoapSessionEntity();
        if (session && session->IsSessionKeyExpired()) {
            DeleteDeviceInfo(device->GetDeviceId());
        }
    }
}

void IotDeviceInfoCache::DeleteAll()
{
    deviceInfoMap_.clear();
    IotDeviceInfoManager::DeleteAll();
}

} // namespace IotcManagement
} // namespace OHOS
