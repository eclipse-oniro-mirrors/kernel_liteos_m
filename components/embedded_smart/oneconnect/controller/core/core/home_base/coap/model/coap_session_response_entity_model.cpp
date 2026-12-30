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

#include "coap_session_response_entity_model.h"
#include "iotc_json_object.h"
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {

CoapSessionResponseEntityModel::CoapSessionResponseEntityModel()
    : BaseEntityModel()
{
}

int32_t CoapSessionResponseEntityModel::GetErrcode() const
{
    return errcode_;
}

void CoapSessionResponseEntityModel::SetErrcode(int32_t errcode)
{
    errcode_ = errcode;
}

std::string CoapSessionResponseEntityModel::GetSessId() const
{
    return sessId_;
}

void CoapSessionResponseEntityModel::SetSessId(const std::string& sessId)
{
    sessId_ = sessId;
}

int32_t CoapSessionResponseEntityModel::GetModeResp() const
{
    return modeResp_;
}

void CoapSessionResponseEntityModel::SetModeResp(int32_t modeResp)
{
    modeResp_ = modeResp;
}

std::string CoapSessionResponseEntityModel::GetSn2() const
{
    return sn2_;
}

void CoapSessionResponseEntityModel::SetSn2(const std::string& sn2)
{
    sn2_ = sn2;
}

int32_t CoapSessionResponseEntityModel::GetSeq() const
{
    return seq_;
}

void CoapSessionResponseEntityModel::SetSeq(int32_t seq)
{
    seq_ = seq;
}

int32_t CoapSessionResponseEntityModel::GetDtlsPort() const
{
    return dtlsPort_;
}

void CoapSessionResponseEntityModel::SetDtlsPort(int32_t dtlsPort)
{
    dtlsPort_ = dtlsPort;
}

std::string CoapSessionResponseEntityModel::GetAppIp() const
{
    return appIp_;
}

void CoapSessionResponseEntityModel::SetAppIp(const std::string& appIp)
{
    appIp_ = appIp;
}

std::string CoapSessionResponseEntityModel::Serialize() const
{
    IotcJsonObject* rootJson = IotcJsonObject::CreateObject();
    if (rootJson == nullptr || rootJson->GetJsonObject() == nullptr) {
        IOTC_LOGE("create json object fail");
        return "";
    }

    rootJson->AddNumber2Obj("errcode", errcode_);
    rootJson->AddString2Obj("sessId", sessId_);
    rootJson->AddNumber2Obj("modeResp", modeResp_);
    rootJson->AddString2Obj("sn2", sn2_);
    rootJson->AddNumber2Obj("seq", seq_);
    rootJson->AddNumber2Obj("dtlsPort", dtlsPort_);
    rootJson->AddString2Obj("appIp", appIp_);

    std::string jsonStr = rootJson->Print2String();
    rootJson->DeleteJson();
    delete rootJson;
    return jsonStr;
}

bool CoapSessionResponseEntityModel::Deserialize(const std::string& buf)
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

    errcode_ = rootJson->GetNumber("errcode", -1);
    sessId_ = rootJson->GetString("sessId");
    modeResp_ = rootJson->GetNumber("modeResp", -1);
    sn2_ = rootJson->GetString("sn2");
    seq_ = rootJson->GetNumber("seq", -1);
    dtlsPort_ = rootJson->GetNumber("dtlsPort", -1);
    appIp_ = rootJson->GetString("appIp");

    rootJson->DeleteJson();
    delete rootJson;
    return true;
}

} // namespace IotcManagement
} // namespace OHOS