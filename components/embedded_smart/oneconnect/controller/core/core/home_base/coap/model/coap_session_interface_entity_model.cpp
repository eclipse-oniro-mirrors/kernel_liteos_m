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

#include "coap_session_interface_entity_model.h"
#include "iotc_json_object.h"
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {

CoapSessionInterfaceEntityModel::CoapSessionInterfaceEntityModel()
    : BaseEntityModel()
{
}

int32_t CoapSessionInterfaceEntityModel::GetType() const
{
    return type_;
}

void CoapSessionInterfaceEntityModel::SetType(int32_t type)
{
    type_ = type;
}

int32_t CoapSessionInterfaceEntityModel::GetModeSupport() const
{
    return modeSupport_;
}

void CoapSessionInterfaceEntityModel::SetModeSupport(int32_t modeSupport)
{
    modeSupport_ = modeSupport;
}

std::string CoapSessionInterfaceEntityModel::GetSn1() const
{
    return sn1_;
}

void CoapSessionInterfaceEntityModel::SetSn1(const std::string& sn1)
{
    sn1_ = sn1;
}

int32_t CoapSessionInterfaceEntityModel::GetSeq() const
{
    return seq_;
}

void CoapSessionInterfaceEntityModel::SetSeq(int32_t seq)
{
    seq_ = seq;
}

std::string CoapSessionInterfaceEntityModel::GetUuid() const
{
    return uuid_;
}

void CoapSessionInterfaceEntityModel::SetUuid(const std::string& uuid)
{
    uuid_ = uuid;
}

std::string CoapSessionInterfaceEntityModel::GetDestIp() const
{
    return destIp_;
}

void CoapSessionInterfaceEntityModel::SetDestIp(const std::string& destIp)
{
    destIp_ = destIp;
}

std::string CoapSessionInterfaceEntityModel::Serialize() const
{
    IotcJsonObject* rootJson = IotcJsonObject::CreateObject();
    if (rootJson == nullptr || rootJson->GetJsonObject() == nullptr) {
        IOTC_LOGE("create json object fail");
        return "";
    }

    rootJson->AddNumber2Obj("type", type_);
    rootJson->AddNumber2Obj("modeSupport", modeSupport_);
    rootJson->AddString2Obj("sn1", sn1_);
    rootJson->AddNumber2Obj("seq", seq_);
    rootJson->AddString2Obj("uuid", uuid_);
    rootJson->AddString2Obj("destIp", destIp_);

    std::string jsonStr = rootJson->Print2String();
    rootJson->DeleteJson();
    delete rootJson;
    return jsonStr;
}

bool CoapSessionInterfaceEntityModel::Deserialize(const std::string& buf)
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

    type_ = rootJson->GetNumber("type", -1);
    modeSupport_ = rootJson->GetNumber("modeSupport", -1);
    sn1_ = rootJson->GetString("sn1");
    seq_ = rootJson->GetNumber("seq", -1);
    uuid_ = rootJson->GetString("uuid");
    destIp_ = rootJson->GetString("destIp");

    rootJson->DeleteJson();
    delete rootJson;
    return true;
}

} // namespace IotcManagement
} // namespace OHOS