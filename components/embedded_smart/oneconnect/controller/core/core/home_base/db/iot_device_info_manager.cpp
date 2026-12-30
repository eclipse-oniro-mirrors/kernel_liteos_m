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

#include "iot_device_info_manager.h"
#include "iot_connect_db.h"
#include "iotc_log.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

std::shared_ptr<IotDeviceInfoTable> IotDeviceInfoManager::GetIotDeviceInfoFromDB(const std::string& deviceId)
{
    if (deviceId.empty()) {
        IOTC_LOGW("IotDeviceInfoManager::GetIotDeviceInfoFromDB deviceId is empty");
        return nullptr;
    }

    IotDeviceInfoTable queryTable;
    queryTable.SetDeviceId(deviceId);
    auto result = IotConnectDB::GetInstance().QueryByKey(queryTable);
    if (!result) {
        IOTC_LOGW("IotDeviceInfoManager::GetIotDeviceInfoFromDB query result is null");
        return nullptr;
    }

    return std::dynamic_pointer_cast<IotDeviceInfoTable>(result);
}

int32_t IotDeviceInfoManager::UpdateDeviceInfo(const IotDeviceInfoTable& iotDevTable)
{
    if (iotDevTable.GetKeyValue().empty()) {
        IOTC_LOGW("IotDeviceInfoManager::UpdateDeviceInfo param is invalid");
        return CommonConstants::COMMON_FAILED;
    }

    return IotConnectDB::GetInstance().UpdateByKey(iotDevTable);
}

std::vector<std::shared_ptr<IotDeviceInfoTable>> IotDeviceInfoManager::QueryAllDevice()
{
    std::vector<std::shared_ptr<IotDeviceInfoTable>> results;

    IotDeviceInfoTable queryTable;
    auto iotDevs = IotConnectDB::GetInstance().QueryAll(queryTable);
    for (const auto& intent : iotDevs) {
        if (!intent) {
            continue;
        }
        auto iotDev = std::dynamic_pointer_cast<IotDeviceInfoTable>(intent);
        if (!iotDev) {
            continue;
        }
        if (!iotDev->GetIotCoapSessionEntity()) {
            IotDeviceInfoManager::DeleteAuthCode(iotDev->GetDeviceId());
            continue;
        }
        results.push_back(iotDev);
    }

    return results;
}

void IotDeviceInfoManager::DeleteAll()
{
    IotDeviceInfoTable table;
    int32_t ret = IotConnectDB::GetInstance().Clear(table);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("IotDeviceInfoManager::DeleteAll clear failed, ret: %{public}d", ret);
    }
}

void IotDeviceInfoManager::DeleteAuthCode(const std::string& deviceId)
{
    if (deviceId.empty()) {
        IOTC_LOGW("IotDeviceInfoManager::DeleteAuthCode deviceId is empty");
        return;
    }

    IotDeviceInfoTable queryTable;
    queryTable.SetDeviceId(deviceId);
    IotConnectDB::GetInstance().DeleteByKey(queryTable);
}

} // namespace IotcManagement
} // namespace OHOS