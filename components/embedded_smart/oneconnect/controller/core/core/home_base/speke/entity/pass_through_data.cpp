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

#include "pass_through_data.h"
#include "iotc_log.h"
#include "security_adapter.h"
#include "operation_code.h"
#include "message_code.h"
#include "common_util.h"

namespace OHOS {
namespace IotcManagement {

PassThroughData::PassThroughData(const std::string& securityJson, const std::string& sessionId,
    uint32_t protocolVersion)
    : sessionId_(sessionId), protocolVersion_(protocolVersion)
{
    securityData_.ParseIntoOwned(securityJson);
    std::shared_ptr<IdentityInfo> localIdentityInfo = SecurityAdapter::GetInstance().GetLocalIdentityInfo();
    if (localIdentityInfo != nullptr) {
        phoneUuid_ = localIdentityInfo->GetPhoneUuid();
        authIdBytes_ = localIdentityInfo->GetAuthIdBytes();
    } else {
        phoneUuid_.clear();
        authIdBytes_.clear();
    }
}

PassThroughData::~PassThroughData()
{
    securityData_.DeleteJson();
}

std::string PassThroughData::GetSessionId() const
{
    if (!securityData_.HasObject(CommonConstants::KEY_SESSION_ID)) {
        return "";
    }
    return securityData_.GetString(CommonConstants::KEY_SESSION_ID);
}

std::string PassThroughData::ToJson(uint32_t protocolVersion) const
{
    uint32_t ver = (protocolVersion != 0) ? protocolVersion : protocolVersion_;
    if (ver == CommonConstants::PROTOCOL_VERSION_V2) {
        return ToJsonV2();
    }
    return ToJsonV1();
}

std::string PassThroughData::ToJsonV1() const
{
    IotcJsonObject* jsonObj = IotcJsonObject::CreateObject();
    if (jsonObj == nullptr || jsonObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("ToJsonV1 create root json object failed");
        if (jsonObj != nullptr) delete jsonObj;
        return "";
    }
    int32_t ret = jsonObj->AddString2Obj(CommonConstants::KEY_SESSION_ID, sessionId_);
    ret = jsonObj->AddString2Obj(CommonConstants::KEY_PUUID, phoneUuid_);

    if (GetOperationType() == OperationCode::AUTH_KEY_AGREEMENT) {
        std::string authIdHex = CommonUtil::ToHexString(authIdBytes_);
        ret = jsonObj->AddString2Obj(CommonConstants::KEY_AUTH_ID, authIdHex);
    }
    ret = jsonObj->AddString2Obj(CommonConstants::KEY_CMD, CommonConstants::CMD_NEGO);
    ret = jsonObj->AddNumber2Obj(CommonConstants::AUTH_TYPE, 1);

    IotcJsonObject* securityDataObj = IotcJsonObject::Duplicate(securityData_, true);
    if (securityDataObj == nullptr || securityDataObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("ToJsonV1 duplicate security data object failed");
        if (securityDataObj != nullptr) delete securityDataObj;
        jsonObj->DeleteJson();
        delete jsonObj;
        return "";
    }
    ret = jsonObj->AddItem2Obj(CommonConstants::KEY_SECURITY_DATA, *securityDataObj);
    if (ret != static_cast<int32_t>(JsonErrCode::OK)) {
        IOTC_LOGE("ToJsonV1 add securityData failed, ret=%d", ret);
        securityDataObj->DeleteJson();
        delete securityDataObj;
        jsonObj->DeleteJson();
        delete jsonObj;
        return "";
    }
    std::string josnStr = jsonObj->Print2String();
    jsonObj->DeleteJson();
    delete jsonObj;
    delete securityDataObj;
    return josnStr;
}

std::string PassThroughData::ToJsonV2() const
{
    IotcJsonObject* jsonObj = IotcJsonObject::CreateObject();
    if (jsonObj == nullptr || jsonObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("PassThroughData::ToJsonV2 create root json object failed");
        if (jsonObj != nullptr) delete jsonObj;
        return "";
    }
    jsonObj->AddString2Obj(CommonConstants::KEY_SESSION_ID, sessionId_);

    IotcJsonObject* payload = securityData_.GetObj(CommonConstants::KEY_PAYLOAD);
    if (payload == nullptr || payload->GetJsonObject() == nullptr) {
        IOTC_LOGE("PassThroughData::ToJsonV2 payload missing");
        jsonObj->DeleteJson();
        delete jsonObj;
        return "";
    }
    int32_t messageId = securityData_.GetNumber(CommonConstants::KEY_MESSAGE, OperationCode::UNKNOWN);

    switch (messageId) {
        case MessageCode::SPEKE_REQUEST: {
            jsonObj->AddString2Obj(CommonConstants::KEY_MSG_ID, CommonConstants::MSG_ID_SPEKE_MSG1);
            IotcJsonObject* version = payload->GetObj(CommonConstants::KEY_VERSION);
            if (version != nullptr && version->GetJsonObject() != nullptr) {
                std::string cur = version->GetString(CommonConstants::KEY_CURRENT_VERSION);
                jsonObj->AddString2Obj(CommonConstants::KEY_VERSION, cur);
            }
            break;
        }
        case MessageCode::SPEKE_RESPONSE: {
            jsonObj->AddString2Obj(CommonConstants::KEY_MSG_ID, CommonConstants::MSG_ID_SPEKE_MSG2);
            std::string challenge = payload->GetString(CommonConstants::FIELD_CHALLENGE);
            std::string salt = payload->GetString(CommonConstants::FIELD_SALT);
            std::string epk = payload->GetString(CommonConstants::FIELD_ED_PUBLIC);
            jsonObj->AddString2Obj(CommonConstants::KEY_CHALLENGE1, challenge);
            jsonObj->AddString2Obj(CommonConstants::FIELD_SALT, salt);
            jsonObj->AddString2Obj(CommonConstants::KEY_PK1, epk);
            break;
        }
        case MessageCode::SPEKE_CLIENT_CONFIRM: {
            jsonObj->AddString2Obj(CommonConstants::KEY_MSG_ID, CommonConstants::MSG_ID_SPEKE_MSG3);
            std::string challenge = payload->GetString(CommonConstants::FIELD_CHALLENGE);
            std::string epk = payload->GetString(CommonConstants::FIELD_ED_PUBLIC);
            std::string kcf = payload->GetString(CommonConstants::FIELD_CONFIG_DATA);
            jsonObj->AddString2Obj(CommonConstants::KEY_CHALLENGE2, challenge);
            jsonObj->AddString2Obj(CommonConstants::KEY_PK2, epk);
            jsonObj->AddString2Obj(CommonConstants::KEY_KCFDATA2, kcf);
            break;
        }
        case MessageCode::SPEKE_SERVER_CONFIRM: {
            jsonObj->AddString2Obj(CommonConstants::KEY_MSG_ID, CommonConstants::MSG_ID_SPEKE_MSG4);
            std::string kcf = payload->GetString(CommonConstants::FIELD_CONFIG_DATA);
            jsonObj->AddString2Obj(CommonConstants::KEY_KCFDATA1, kcf);
            break;
        }
        default:
            IOTC_LOGE("PassThroughData::ToJsonV2 unknown messageId=%{public}d", messageId);
            jsonObj->DeleteJson();
            delete jsonObj;
            return "";
    }

    std::string jsonStr = jsonObj->Print2String();
    jsonObj->DeleteJson();
    delete jsonObj;
    return jsonStr;
}

std::string PassThroughData::GetSecurityDataObject() const
{
    if (securityData_.HasObject(CommonConstants::KEY_SECURITY_DATA)) {
        IotcJsonObject* jsonObj = securityData_.GetObj(CommonConstants::KEY_SECURITY_DATA);
        if (jsonObj == nullptr || jsonObj->GetJsonObject() == nullptr) {
            return "";
        }
        std::string result = jsonObj->Print2String();
        return result;
    }

    // V2 扁平报文: 由 msgId 反向还原为内部嵌套结构。
    if (!securityData_.HasObject(CommonConstants::KEY_MSG_ID)) {
        return "";
    }
    std::string msgId = securityData_.GetString(CommonConstants::KEY_MSG_ID);
    IotcJsonObject* outObj = IotcJsonObject::CreateObject();
    if (outObj == nullptr || outObj->GetJsonObject() == nullptr) {
        if (outObj != nullptr) delete outObj;
        return "";
    }
    IotcJsonObject* payload = IotcJsonObject::CreateObject();
    if (payload == nullptr || payload->GetJsonObject() == nullptr) {
        if (payload != nullptr) delete payload;
        outObj->DeleteJson();
        delete outObj;
        return "";
    }

    if (msgId == CommonConstants::MSG_ID_SPEKE_MSG1) {
        outObj->AddNumber2Obj(CommonConstants::KEY_MESSAGE, MessageCode::SPEKE_REQUEST);
        IotcJsonObject* version = IotcJsonObject::CreateObject();
        if (version != nullptr && version->GetJsonObject() != nullptr) {
            std::string cur = securityData_.GetString(CommonConstants::KEY_VERSION);
            version->AddString2Obj(CommonConstants::KEY_CURRENT_VERSION, cur);
            version->AddString2Obj(CommonConstants::KEY_MIN_VERSION, cur);
            payload->AddItem2Obj(CommonConstants::KEY_VERSION, *version);
            version->DeleteJson();
            delete version;
        }
        payload->AddNumber2Obj(CommonConstants::KEY_OPERATION_CODE, OperationCode::AUTH_KEY_AGREEMENT);
    } else if (msgId == CommonConstants::MSG_ID_SPEKE_MSG2) {
        outObj->AddNumber2Obj(CommonConstants::KEY_MESSAGE, MessageCode::SPEKE_RESPONSE);
        IotcJsonObject* version = IotcJsonObject::CreateObject();
        if (version != nullptr && version->GetJsonObject() != nullptr) {
            version->AddString2Obj(CommonConstants::KEY_CURRENT_VERSION, CommonConstants::VERSION_V2);
            version->AddString2Obj(CommonConstants::KEY_MIN_VERSION, CommonConstants::VERSION_V2);
            payload->AddItem2Obj(CommonConstants::KEY_VERSION, *version);
            version->DeleteJson();
            delete version;
        }
        payload->AddString2Obj(CommonConstants::FIELD_CHALLENGE,
            securityData_.GetString(CommonConstants::KEY_CHALLENGE1));
        payload->AddString2Obj(CommonConstants::FIELD_SALT,
            securityData_.GetString(CommonConstants::FIELD_SALT));
        payload->AddString2Obj(CommonConstants::FIELD_ED_PUBLIC,
            securityData_.GetString(CommonConstants::KEY_PK1));
        if (securityData_.HasObject(CommonConstants::KEY_ITERATIONS)) {
            payload->AddNumber2Obj(CommonConstants::KEY_ITERATIONS,
                securityData_.GetNumber(CommonConstants::KEY_ITERATIONS, 0));
        }
    } else if (msgId == CommonConstants::MSG_ID_SPEKE_MSG3) {
        outObj->AddNumber2Obj(CommonConstants::KEY_MESSAGE, MessageCode::SPEKE_CLIENT_CONFIRM);
        payload->AddString2Obj(CommonConstants::FIELD_CHALLENGE,
            securityData_.GetString(CommonConstants::KEY_CHALLENGE2));
        payload->AddString2Obj(CommonConstants::FIELD_ED_PUBLIC,
            securityData_.GetString(CommonConstants::KEY_PK2));
        payload->AddString2Obj(CommonConstants::FIELD_CONFIG_DATA,
            securityData_.GetString(CommonConstants::KEY_KCFDATA2));
    } else if (msgId == CommonConstants::MSG_ID_SPEKE_MSG4) {
        outObj->AddNumber2Obj(CommonConstants::KEY_MESSAGE, MessageCode::SPEKE_SERVER_CONFIRM);
        payload->AddString2Obj(CommonConstants::FIELD_CONFIG_DATA,
            securityData_.GetString(CommonConstants::KEY_KCFDATA1));
    } else {
        outObj->DeleteJson();
        delete outObj;
        payload->DeleteJson();
        delete payload;
        return "";
    }

    outObj->AddItem2Obj(CommonConstants::KEY_PAYLOAD, *payload);
    payload->DeleteJson();
    delete payload;
    std::string result = outObj->Print2String();
    outObj->DeleteJson();
    delete outObj;
    return result;
}

int32_t PassThroughData::GetOperationType() const
{
    if (!securityData_.HasObject(CommonConstants::KEY_PAYLOAD)) {
        return OperationCode::UNKNOWN;
    }
    IotcJsonObject* payload = securityData_.GetObj(CommonConstants::KEY_PAYLOAD);
    if (payload == nullptr) {
        return OperationCode::UNKNOWN;
    }
    int32_t operationCode = payload->GetNumber(CommonConstants::KEY_OPERATION_CODE, OperationCode::UNKNOWN);
    return operationCode;
}

} // namespace IotcManagement
} // namespace OHOS