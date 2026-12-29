/*
 * Copyright (c) 2025-2025 Huawei Device Co., Ltd.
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

#include "iotc_coap_control_manager.h"
#include "iotc_log.h"
#include "iotc_constants.h"
#include "iotc_coap_constant.h"
#include "iotc_json_object.h"
#include "iot_coap_session_entity.h"
#include "iot_coap_control_builder.h"
#include "iot_coap_config_builder.h"
#include "iot_device_info_cache.h"
#include "iot_deviceInfo_table.h"
#include "iot_security_manager.h"
#include "crypto_random.h"
#include "common_util.h"
#include "crypto_sha256.h"
#include "session_structure.h"
#include "speke_callback.h"

namespace OHOS {
namespace IotcManagement {

namespace {
constexpr int32_t COAP_MODE_SUPPORT_AES_GCM = 1 << 2;
constexpr size_t COAP_SESSION_ID_HEX_LEN = 32;
constexpr size_t COAP_SN_HEX_LEN = 16;

bool IsHexFieldValid(const std::string& value, size_t hexLen)
{
    return value.size() == hexLen && CommonUtil::ToBytesFromHex(value).size() == hexLen / 2;
}

void ReleaseJsonObject(IotcJsonObject*& jsonObj)
{
    if (jsonObj != nullptr) {
        jsonObj->DeleteJson();
        delete jsonObj;
        jsonObj = nullptr;
    }
}

std::string NormalizeResourcePath(const std::string& resource)
{
    if (resource.empty() || resource.front() == '/') {
        return resource;
    }
    return "/" + resource;
}

std::string BuildRegisterStatus(int32_t status)
{
    IotcJsonObject* statusData = IotcJsonObject::CreateObject();
    if (statusData == nullptr || statusData->GetJsonObject() == nullptr) {
        if (statusData != nullptr) {
            delete statusData;
        }
        return CommonConstants::JSON_OBJECT;
    }
    statusData->AddNumber2Obj(CommonConstants::STATUS, status);
    std::string result = statusData->Print2String();
    statusData->DeleteJson();
    delete statusData;
    return result.empty() ? CommonConstants::JSON_OBJECT : result;
}

std::string BuildCloudSetupBody(const WifiConfigNetParam& params)
{
    IotcJsonObject* body = IotcJsonObject::CreateObject();
    if (body == nullptr || body->GetJsonObject() == nullptr) {
        if (body != nullptr) {
            delete body;
        }
        return CommonConstants::EMPTY_STRING;
    }
    body->AddString2Obj(CommonConstants::DEV_ID, params.authInfo.devId);
    body->AddString2Obj(CommonConstants::AUTH_CODE_ID, params.authInfo.authCodeId);
    body->AddString2Obj(CommonConstants::AUTH_CODE, params.authInfo.authCode);
    body->AddString2Obj(CommonConstants::UID_HASH, params.authInfo.uidHash);
    std::string result = body->Print2String();
    body->DeleteJson();
    delete body;
    return result;
}
} // namespace

IotCoapControlManager::IotCoapControlManager()
{
    IOTC_LOGI("IotCoapControlManager constructor");
}

IotCoapControlManager& IotCoapControlManager::GetInstance()
{
    static IotCoapControlManager instance;
    return instance;
}

int32_t IotCoapControlManager::ConnectDeviceByAuth(const DeviceInfo& deviceInfo, const IotAuthEntity& authInfo,
    std::shared_ptr<BaseCallback> callback)
{
    IOTC_LOGI("ConnectDeviceByAuth udid = %{public}s", deviceInfo.udid.c_str());
    auto session = GetCoapSession(deviceInfo.deviceId);
    if (session != nullptr && session->IsSessionReusable()) {
        const std::string& discoveredSessId = deviceInfo.localControlDeviceInfo.sessId;
        const bool deviceSessionMissing = discoveredSessId.empty();
        const bool sessionIdChanged = !deviceSessionMissing && discoveredSessId != session->GetSessionId();
        if (!deviceSessionMissing && !sessionIdChanged) {
            IOTC_LOGI("Reuse valid CoAP session");
            InitSessionStructure(deviceInfo.udid, session, callback);
            return CommonConstants::COMMON_SUCCESS;
        }
        IOTC_LOGI("COAP_SESSION_DIAG discovered session is %{public}s; create a new session",
            deviceSessionMissing ? "missing" : "different");
    } else {
        // GetCoapSession returns a default entity when no record exists. It has no
        // negotiated session ID/auth code and must proceed through Create Session.
        IOTC_LOGI("No reusable CoAP session; create a new session");
    }
    bool isMyDevice = CheckAuth(deviceInfo, authInfo);
    if (!isMyDevice) {
        IOTC_LOGI("Auth Authentication failed");
        callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_AUTH_INVALID, "", "Auth Authentication failed");
        return CommonConstants::IOTC_CONNECT_ERR_AUTH_INVALID;
    }
    CoapSessionInterfaceEntityModel entity = GetCreateSessionEntity();
    std::string entityJson = entity.Serialize();
    std::string sn1 = entity.GetSn1();
    auto entityCallback = std::make_shared<EntityResponseCallbackImpl>();
    entityCallback->onResponse = [this, deviceInfo, sn1, authInfo, callback](BaseEntityModel* response) {
        if (response == nullptr || response->responseData.empty()) {
            IOTC_LOGW("EntityResponseCallbackImpl::OnResponse response nullptr");
            callback->OnResult(CommonConstants::COMMON_FAILED, "", "Create Session response is empty");
            return;
        }
        HandleCreateSession(deviceInfo, sn1, response, authInfo, callback);
    };
    coapApi_->SendIotCreateSession(deviceInfo.baseUrl, entityJson,
        CoapCommon::COAP_SERVER_PORT_LOCAL_CONTROL_TYPE, entityCallback);
    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotCoapControlManager::ConnectDeviceByPinCode(const DeviceInfo& deviceInfo, const std::string& udid, const std::string& pinCode,
    std::shared_ptr<BaseCallback> callback)
{
    IOTC_LOGI("ConnectDeviceByPinCode udid = %{public}s", udid.c_str());

    if (callback == nullptr) {
        IOTC_LOGE("ConnectDeviceByPinCode callback is null");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    if (isCoapConnecting_.exchange(true)) {
        callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_CONNECT_REPEATEDLY, "",
            "COAP Connecting, do not connect repeatedly");
        return CommonConstants::COMMON_SUCCESS;
    }
    if (deviceInfo.baseUrl.empty()) {
        isCoapConnecting_.store(false);
        IOTC_LOGE("ConnectDeviceByPinCode baseUrl empty");
        callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_COAP_NET_CONN_FAILED, "",
            "device baseUrl is empty");
        return CommonConstants::COMMON_FAILED;
    }
    StartNegotiateSpeke(udid, deviceInfo.baseUrl, pinCode, callback);
    return CommonConstants::COMMON_SUCCESS;
}

bool IotCoapControlManager::IsConnectedDevice(const DeviceInfo& deviceInfo)
{
    auto iter = sessionMap_.find(deviceInfo.udid);
    if (iter != sessionMap_.end()) {
        return true;
    }
    return false;
}

std::shared_ptr<CoapInfoBuilder> IotCoapControlManager::GetCommandBuilder(const DeviceInfo& device,
    const IotCustomInfoParam& params)
{
    auto structure = GetSessionStructure(device.udid);
    if (!structure) {
        IOTC_LOGE("GetCommandBuilder structure is null");
        return nullptr;
    }
    IotcJsonObject* commData = IotcJsonObject::CreateObject();
    if (commData == nullptr || commData->GetJsonObject() == nullptr) {
        IOTC_LOGE("GetCommandBuilder create json failed");
        ReleaseJsonObject(commData);
        return nullptr;
    }
    IotcJsonObject* bodyData = IotcJsonObject::Parse(params.body);
    if (bodyData == nullptr || bodyData->GetJsonObject() == nullptr) {
        IOTC_LOGE("GetCommandBuilder create body json failed");
        ReleaseJsonObject(commData);
        ReleaseJsonObject(bodyData);
        return nullptr;
    }

    int32_t ret = commData->AddItem2Obj(CommonConstants::DATA, *bodyData);
    if (ret != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("GetCommandBuilder add data json failed");
        ReleaseJsonObject(commData);
        ReleaseJsonObject(bodyData);
        return nullptr;
    }

    if (params.serviceName == SERVICE_NAME::ADV_SERVICE_TYPE_CLOUD_SETUP) {
        std::string payload = commData->Print2String();
        auto build = std::make_shared<IotCoapConfigBuilder>(device.baseUrl, CoapCommon::DEFAULT_COAP_PORT,
            payload, structure->decoder_);
        ReleaseJsonObject(bodyData);
        ReleaseJsonObject(commData);
        return build;
    } else if (params.serviceName == SERVICE_NAME::ADV_SERVICE_SEC_CUSTOM_DATA) {
        std::string sid = bodyData->GetString("sid");
        if (sid.empty()) {
            sid = bodyData->GetString("serviceId");
        }
        int32_t sequence = structure->coapSession_->IncrementAndGet();
        if (commData->AddNumber2Obj(CommonConstants::SEQ, sequence) !=
            CommonConstants::COMMON_SUCCESS) {
            IOTC_LOGE("GetCommandBuilder add seq json failed");
            ReleaseJsonObject(commData);
            ReleaseJsonObject(bodyData);
            return nullptr;
        }
        std::vector<std::pair<int32_t, std::string>> options = {};
        int32_t sessionKey = static_cast<int32_t>(CoapOptionEnum::SESSION_ID);
        int32_t sequenceKey = static_cast<int32_t>(CoapOptionEnum::SEQUENCE_NUMBER);
        std::vector<uint8_t> sessionIdBytes =
            CommonUtil::ToBytesFromHex(structure->coapSession_->GetSessionId());
        if (sessionIdBytes.size() != 16) {
            IOTC_LOGE("GetCommandBuilder invalid sessionId hex=%{public}s",
                structure->coapSession_->GetSessionId().c_str());
            ReleaseJsonObject(bodyData);
            ReleaseJsonObject(commData);
            return nullptr;
        }
        options.push_back({sessionKey, std::string(sessionIdBytes.begin(), sessionIdBytes.end())});
        options.push_back({sequenceKey, std::to_string(sequence)});
        std::string payload = commData->Print2String();
        auto build = std::make_shared<IotCoapControlBuilder>(device.baseUrl, CoapCommon::LOCAL_CONTROL_PORT,
            payload, structure->decoder_, options);
        if (!sid.empty()) {
            build->SetUri(NormalizeResourcePath(sid));
        }
        if (!UpdateCoapSession(device.deviceId, structure->coapSession_)) {
            IOTC_LOGE("GetCommandBuilder persist CoAP sequence failed, sequence=%{public}d", sequence);
            ReleaseJsonObject(bodyData);
            ReleaseJsonObject(commData);
            return nullptr;
        }
        ReleaseJsonObject(bodyData);
        ReleaseJsonObject(commData);
        return build;
    }
    IOTC_LOGE("getCommandBuilder serviceName warn. serviceName is %{public}s", params.serviceName.c_str());
    ReleaseJsonObject(commData);
    ReleaseJsonObject(bodyData);
    return nullptr;
}

void IotCoapControlManager::CleanDeviceData(const DeviceInfo& device)
{
    isCoapConnecting_.store(false);
    IotDeviceInfoCache::GetInstance().RemoveDeviceCache(device.deviceId);
}

void IotCoapControlManager::InvalidateSession(const DeviceInfo& device)
{
    IotBaseControlManager::InvalidateSession(device);
    if (!IotDeviceInfoCache::GetInstance().InvalidateCoapSession(device.deviceId)) {
        IOTC_LOGW("COAP_SESSION_DIAG failed to invalidate persisted session deviceId=%{public}s",
            device.deviceId.c_str());
    }
}

std::shared_ptr<IotCoapSessionEntity> IotCoapControlManager::GetCoapSession(const std::string& deviceID)
{
    auto table = IotDeviceInfoCache::GetInstance().GetIotDeviceInfo(deviceID);
    if (table) {
        auto storedSession = table->GetIotCoapSessionEntity();
        if (storedSession) {
            auto coapSession = std::make_shared<IotCoapSessionEntity>();
            coapSession->InitSerializedData(storedSession);
            return coapSession;
        }
        IOTC_LOGW("Stored CoAP session is null");
    }
    return std::make_shared<IotCoapSessionEntity>();
}

void IotCoapControlManager::InitSessionStructure(const std::string& udid, std::shared_ptr<IotCoapSessionEntity> coapSession,
        std::shared_ptr<BaseCallback> callback)
{
    auto sessionManager = std::make_shared<IotSecurityManager>(coapSession, SecurityType::TYPE_GCM);
    bool ret = sessionManager->Init();
    if (!ret) {
        IOTC_LOGW("sessionManager init fail");
        callback->OnResult(CommonConstants::COMMON_FAILED, "", "sessionManager init fail");
        return;
    }
    auto structure = std::make_shared<SessionStructure>(sessionManager, coapSession);
    AddSessionStructure(udid, structure);
    callback->OnResult(CommonConstants::COMMON_SUCCESS, "", "sessionManager init success");
}

bool IotCoapControlManager::CheckAuth(const DeviceInfo& deviceInfo, const IotAuthEntity& authInfo)
{
    IOTC_LOGI("CheckAuth: scannedDeviceId=%{public}s requestDeviceId=%{public}s "
        "scannedAuthCodeId=%{public}s requestAuthCodeId=%{public}s",
        deviceInfo.deviceId.c_str(), authInfo.devId.c_str(),
        deviceInfo.localControlDeviceInfo.authCodeId.c_str(), authInfo.authCodeId.c_str());
    if (deviceInfo.deviceId.empty() || authInfo.devId.empty()) {
        IOTC_LOGE("devId does not exist");
        return false;
    }
    if (deviceInfo.deviceId == authInfo.devId && deviceInfo.localControlDeviceInfo.authCodeId == authInfo.authCodeId) {
      return true;
    }
    return false;
}

CoapSessionInterfaceEntityModel IotCoapControlManager::GetCreateSessionEntity()
{
    IotCoapSessionEntity iotCoapSessionEntity;
    CoapSessionInterfaceEntityModel entity;
    entity.SetSn1(CryptoRandom::GenerateRandomHexString(8));
    entity.SetSeq(iotCoapSessionEntity.IncrementAndGet());
    entity.SetType(CommonConstants::DEFAULT_INT_ONE);
    // The local-control peer supports AES-GCM (bit 2) and the controller
    // always initializes the resulting session with SecurityType::TYPE_GCM.
    entity.SetModeSupport(COAP_MODE_SUPPORT_AES_GCM);
    return entity;
}

std::shared_ptr<IotCoapSessionEntity> IotCoapControlManager::BuildSessionEntity(const std::string& sn1,
    BaseEntityModel* response, const IotAuthEntity& authInfo)
{
    CoapSessionResponseEntityModel responseModel;
    if (response == nullptr || !responseModel.Deserialize(response->responseData)) {
        IOTC_LOGE("COAP_SESSION_DIAG create-session response parse failed");
        return nullptr;
    }
    if (responseModel.GetErrcode() != CommonConstants::COMMON_SUCCESS ||
        !IsHexFieldValid(responseModel.GetSessId(), COAP_SESSION_ID_HEX_LEN) ||
        !IsHexFieldValid(responseModel.GetSn2(), COAP_SN_HEX_LEN) || responseModel.GetSeq() < 0 ||
        (responseModel.GetModeResp() & COAP_MODE_SUPPORT_AES_GCM) == 0) {
        IOTC_LOGE("COAP_SESSION_DIAG invalid create-session response errcode=%{public}d sessIdLen=%{public}zu "
            "sn2Len=%{public}zu seq=%{public}d modeResp=%{public}d", responseModel.GetErrcode(),
            responseModel.GetSessId().size(), responseModel.GetSn2().size(), responseModel.GetSeq(),
            responseModel.GetModeResp());
        return nullptr;
    }
    auto coapSession = std::make_shared<IotCoapSessionEntity>();
    coapSession->SetRandomNumberOne(sn1);
    coapSession->SetRandomNumberTwo(responseModel.GetSn2());
    coapSession->SetSessionId(responseModel.GetSessId());
    coapSession->SetSequence(responseModel.GetSeq());
    coapSession->SetAuthCode(authInfo.authCode);
    coapSession->SetSessionCreateTime(static_cast<int64_t>(time(nullptr)) * 1000);
    return coapSession;
}

bool IotCoapControlManager::UpdateCoapSession(const std::string& deviceID,
    std::shared_ptr<IotCoapSessionEntity> session)
{
    if (!session || deviceID.empty()) {
        IOTC_LOGW("UpdateCoapSession invalid param");
        return false;
    }
    IotDeviceInfoTable table;
    table.SetDeviceId(deviceID);
    table.SetIotCoapSessionEntity(session);
    if (!IotDeviceInfoCache::GetInstance().UpdateDeviceInfo(table)) {
        IOTC_LOGE("UpdateCoapSession persist failed deviceId=%{public}s sequence=%{public}d",
            deviceID.c_str(), session->GetSequence());
        return false;
    }
    return true;
}

void IotCoapControlManager::HandleCreateSession(const DeviceInfo& deviceInfo, const std::string& sn1, BaseEntityModel* response,
        const IotAuthEntity& authInfo, std::shared_ptr<BaseCallback> callback)
{
    if (response == nullptr || response->errorCode != CommonConstants::COMMON_SUCCESS) {
        IOTC_LOGE("Create Session failed");
        callback->OnResult(response != nullptr ? response->errorCode : CommonConstants::COMMON_FINISH, "", "Create Session failed");
        return;
    }

    if (authInfo.devId.empty() || authInfo.authCode.empty()) {
        IOTC_LOGE("auth invalid parameter");
        callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_AUTH_INVALID, "", "auth invalid parameter");
        return;
    }
    auto session = BuildSessionEntity(sn1, response, authInfo);
    if (!session) {
        callback->OnResult(CommonConstants::COMMON_FAILED, "", "Create Session response is invalid");
        return;
    }
    if (!UpdateCoapSession(authInfo.devId, session)) {
        IOTC_LOGE("HandleCreateSession persist CoAP session failed");
        callback->OnResult(CommonConstants::COMMON_FAILED, "", "Persist CoAP session failed");
        return;
    }
    InitSessionStructure(deviceInfo.udid, session, callback);
}

void IotCoapControlManager::StartNegotiateSpeke(const std::string& udid, const std::string& ipAddress,
    const std::string& pinCode, std::shared_ptr<BaseCallback> callback)
{
    IOTC_LOGI("StartNegotiateSpeke udid=%{public}s ip=%{public}s pinLen=%{public}zu pinHash=%{public}s",
        udid.c_str(), ipAddress.c_str(), pinCode.size(),
        CryptoSha256::CalcSha256HexString(pinCode).c_str());
    if (callback == nullptr) {
        IOTC_LOGE("StartNegotiateSpeke callback is null");
        isCoapConnecting_.store(false);
        return;
    }
    if (!spekeManager_) {
        spekeManager_ = std::make_unique<SpekeNegotiateManager>();
    }
    if (!spekeManager_) {
        IOTC_LOGE("StartNegotiateSpeke spekeManager_ create failed");
        isCoapConnecting_.store(false);
        callback->OnResult(CommonConstants::COMMON_FAILED, "",
            "speke manager not init");
        return;
    }

    auto request = std::make_shared<SpekeRequestOverCoap>();
    request->SetIpAddress(ipAddress);
    request->SetPort(CoapCommon::DEFAULT_COAP_PORT);
    request->SetUrl(CoapCommon::SPEKE_V2_URL);
    request->SetPinCode(pinCode);
    request->SetDeviceId(udid);
    request->SetProtocolType(SPEKE_TYPE::SPEKE_TYPE_SECURITY);

    auto spekeResultCallback = std::make_shared<SpekeResultCallbackImpl>();
    spekeResultCallback->onSuccess = [this, callback, udid](int32_t result, const std::string& object) {
        IOTC_LOGI("StartNegotiateSpeke onSuccess result=%{public}d", result);
        (void)object;
        isCoapConnecting_.store(false);
        if (result != CommonConstants::COMMON_SUCCESS) {
            callback->OnResult(result, CommonConstants::EMPTY_STRING, "speke onFailure");
            return;
        }
        auto coapSession = std::make_shared<IotCoapSessionEntity>();
        std::shared_ptr<SpekeMessageCryptor> cryptor(spekeManager_.get(), [](SpekeMessageCryptor*) {});
        auto sessionStructure = std::make_shared<SessionStructure>(cryptor, coapSession);
        AddSessionStructure(udid, sessionStructure);
        IOTC_LOGI("StartNegotiateSpeke connect onSuccess");
        callback->OnResult(CommonConstants::COMMON_SUCCESS, CommonConstants::EMPTY_STRING, "connect onSuccess");
    };

    spekeResultCallback->onFailure = [this, callback](int32_t errorCode) {
        IOTC_LOGE("StartNegotiateSpeke onFailure code=%{public}d", errorCode);
        isCoapConnecting_.store(false);
        std::string errMsg = "speke onFailure code:" + std::to_string(errorCode);
        callback->OnResult(errorCode, CommonConstants::EMPTY_STRING, errMsg);
    };

    spekeManager_->Start(request, spekeResultCallback);
}

int32_t IotCoapControlManager::StartCoapConfigNet(const WifiConfigNetParam& params, const DeviceInfo& deviceInfo,
    std::shared_ptr<BaseCallback> callback)
{
    if (callback == nullptr) {
        IOTC_LOGE("StartCoapConfigNet callback is null");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    callback->OnResult(CommonConstants::COMMON_FINISH, BuildRegisterStatus(CoapCommon::REGISTER_STATUS_READY),
        "Register Status Change");

    auto connectCallback = std::make_shared<BaseCallbackImpl>();
    connectCallback->onResultFunc = [this, callback, params, deviceInfo](
        int32_t code, const std::string& data, const std::string& msg) {
        if (code != CommonConstants::COMMON_SUCCESS) {
            this->isCoapConnecting_.store(false);
            callback->OnResult(code, data, msg);
            return;
        }
        callback->OnResult(CommonConstants::COMMON_FINISH,
            BuildRegisterStatus(CoapCommon::REGISTER_STATUS_CONNECT_DEVICE_SUCCESS), "Register Status Change");

        IotCustomInfoParam cloudParams;
        cloudParams.udid = params.udid;
        cloudParams.pinCode = params.pinCode;
        cloudParams.authInfo = params.authInfo;
        cloudParams.connectType = ScanAttribute::SCAN_COAP;
        cloudParams.serviceName = SERVICE_NAME::ADV_SERVICE_TYPE_CLOUD_SETUP;
        cloudParams.body = BuildCloudSetupBody(params);
        if (cloudParams.body.empty()) {
            this->isCoapConnecting_.store(false);
            callback->OnResult(CommonConstants::COMMON_FAILED, CommonConstants::EMPTY_STRING,
                "build cloud setup body failed");
            return;
        }
        auto sendCallback = std::make_shared<BaseCallbackImpl>();
        sendCallback->onResultFunc = [this, callback](
            int32_t sendCode, const std::string& sendData, const std::string& sendMsg) {
            if (sendCode != CommonConstants::COMMON_SUCCESS) {
                this->isCoapConnecting_.store(false);
                callback->OnResult(sendCode, sendData, sendMsg);
                return;
            }
            /* 移植适配：配网报文的业务结果在应答载荷里——设备对
             * CloudSetup/v2 回 {"errcode":N}，凭据写入被拒（如另一台控制端的
             * uidHash 不一致）时 N 为设备侧错误码。传输层只认 CoAP 2.xx，上游
             * 因此把拒绝当成功、凭据交付的成败对调用方不可见；这里把业务
             * errcode 提升为配对结果，设备侧错误码原样透传给调用方。 */
            int32_t errcode = CommonConstants::COMMON_SUCCESS;
            IotcJsonObject* respObj = IotcJsonObject::Parse(sendData);
            if (respObj != nullptr && respObj->GetJsonObject() != nullptr) {
                errcode = respObj->GetNumber(CommonConstants::ERR_CODE, CommonConstants::COMMON_SUCCESS);
                respObj->DeleteJson();
                delete respObj;
            } else if (respObj != nullptr) {
                delete respObj;
            }
            if (errcode != CommonConstants::COMMON_SUCCESS) {
                IOTC_LOGE("cloud setup rejected by device, errcode=%{public}d", errcode);
                this->isCoapConnecting_.store(false);
                callback->OnResult(errcode, sendData, "cloud setup rejected by device");
                return;
            }
            callback->OnResult(CommonConstants::COMMON_FINISH,
                BuildRegisterStatus(CoapCommon::REGISTER_STATUS_NETWORK_SET_SUCCESS), "Register Status Change");
            this->isCoapConnecting_.store(false);
            callback->OnResult(CommonConstants::COMMON_SUCCESS, CommonConstants::EMPTY_STRING, "Success");
        };
        SendIotCoapCommand(deviceInfo, cloudParams, sendCallback);
    };
    return ConnectDeviceByPinCode(deviceInfo, params.udid, params.pinCode, connectCallback);
}

} // namespace IotcManagement
} // namespace OHOS
