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

#include "iot_deviceInfo_table.h"
#include "iotc_json_object.h"
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {

IotDeviceInfoTable::IotDeviceInfoTable()
{
}

std::string IotDeviceInfoTable::GetTableName() const
{
    return DeviceInfoTable::TABLE_NAME;
}

std::string IotDeviceInfoTable::GetPrimaryKey() const
{
    return DeviceInfoTable::PRIMARY_KEY;
}

std::string IotDeviceInfoTable::GetKeyValue() const
{
    return deviceId_;
}

void IotDeviceInfoTable::SetDeviceId(const std::string& deviceId)
{
    deviceId_ = deviceId;
}

std::string IotDeviceInfoTable::GetDeviceId() const
{
    return deviceId_;
}

void IotDeviceInfoTable::SetIotCoapSessionEntity(std::shared_ptr<IotCoapSessionEntity> session)
{
    session_ = session;
}

std::shared_ptr<IotCoapSessionEntity> IotDeviceInfoTable::GetIotCoapSessionEntity() const
{
    return session_;
}

std::string IotDeviceInfoTable::Serialize() const
{
    IotcJsonObject* rootJson = IotcJsonObject::CreateObject();
    if (rootJson == nullptr || rootJson->GetJsonObject() == nullptr) {
        IOTC_LOGE("create json object fail");
        return "";
    }

    rootJson->AddString2Obj("deviceId", deviceId_);
    IotcJsonObject* sessionJson = nullptr;
    if (session_ != nullptr) {
        std::string buf = session_->Serialize();
        sessionJson = IotcJsonObject::Parse(buf);
        if (sessionJson == nullptr || sessionJson->GetJsonObject() == nullptr) {
            IOTC_LOGE("create session json object fail");
            rootJson->DeleteJson();
            delete rootJson;
            return "";
        }
        rootJson->AddItem2Obj("session", *sessionJson);
    }
    std::string jsonStr = rootJson->Print2String();
    rootJson->DeleteJson();
    delete rootJson;
    delete sessionJson;
    return jsonStr;
}

bool IotDeviceInfoTable::Deserialize(const std::string& buf)
{
    if (buf.empty()) {
        IOTC_LOGE("buf is empty");
        return false;
    }

    IotcJsonObject* rootJson = IotcJsonObject::Parse(buf);
    if (rootJson == nullptr || rootJson->GetJsonObject() == nullptr) {
        IOTC_LOGE("parse json fail");
        return false;
    }

    deviceId_ = rootJson->GetString("deviceId");

    IotcJsonObject* sessionJson = rootJson->GetObj("session");
    if (sessionJson != nullptr && sessionJson->GetJsonObject() != nullptr) {
        session_ = std::make_shared<IotCoapSessionEntity>();
        std::string buf = sessionJson->Print2String();
        session_->Deserialize(buf);
    }

    rootJson->DeleteJson();
    delete rootJson;
    delete sessionJson;
    return true;
}
} // namespace IotcManagement
} // namespace OHOS