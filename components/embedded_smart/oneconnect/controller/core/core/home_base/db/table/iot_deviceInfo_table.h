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

#ifndef IOT_DEVICE_INFO_TABLE_H
#define IOT_DEVICE_INFO_TABLE_H

#include <string>
#include <memory>
#include "storage_base.h"
#include "iot_coap_session_entity.h"

namespace OHOS {
namespace IotcManagement {

namespace DeviceInfoTable {
constexpr const char* TABLE_NAME = "iot_device_info";
constexpr const char* PRIMARY_KEY = "deviceId";
}

class IotDeviceInfoTable : public IDbEntity {
public:
    IotDeviceInfoTable();
    ~IotDeviceInfoTable() = default;

    std::string GetTableName() const override;

    std::string GetPrimaryKey() const override;

    std::string GetKeyValue() const override;

    std::string Serialize() const override;
    
    bool Deserialize(const std::string& buf) override;

    std::string GetDeviceId() const;

    void SetDeviceId(const std::string& deviceId);

    std::shared_ptr<IotCoapSessionEntity> GetIotCoapSessionEntity() const;

    void SetIotCoapSessionEntity(std::shared_ptr<IotCoapSessionEntity> session);    
private:
    std::string deviceId_;
    std::shared_ptr<IotCoapSessionEntity> session_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOT_DEVICE_INFO_TABLE_H
