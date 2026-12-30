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

#include "speke_task.h"
#include "iotc_log.h"
#include "common_util.h"
#include "return_code.h"
#include "message_code.h"
#include "operation_code.h"
#include "iotc_constants.h"
#include "crypto_random.h"
#include "crypto_kdf.h"
#include "iotc_x25519.h"
#include "iotc_kdf.h"
#include "global_params.h"

namespace OHOS {
namespace IotcManagement {

SpekeTask::SpekeTask(std::shared_ptr<OperationParameter> operationParameter, std::shared_ptr<TaskFeedback> taskFeedback, bool isClient)
    : TaskBase(operationParameter, taskFeedback), returnKeyLen_(0), isClient_(isClient)
{
    hmacKey_.resize(GlobalParams::SESSION_KEY_LENGTH);
    taskStatus_ = std::make_shared<SpekeTaskStatus>(isClient);
}

void SpekeTask::SetPin(const std::string& pin)
{
    pin_ = pin;
}

void SpekeTask::SetKeyLen(int32_t keyLength)
{
    if (keyLength < 0) {
        returnKeyLen_ = 0;
    } else if (static_cast<uint32_t>(keyLength) > GlobalParams::MAX_KEY_LEN) {
        returnKeyLen_ = GlobalParams::MAX_KEY_LEN;
    } else {
        returnKeyLen_ = keyLength;
    }
}

bool SpekeTask::IsSpekeTask() const
{
    return true;
}

int32_t SpekeTask::DoStart()
{
    return SendSpekeStartRequest();
}

int32_t SpekeTask::SendSpekeStartRequest()
{
    IOTC_LOGI("SpekeTask::SendSpekeStartRequest");
    IotcJsonObject* dataJosn = IotcJsonObject::CreateObject();
    if (dataJosn == nullptr || dataJosn->GetJsonObject() == nullptr) {
        IOTC_LOGE("SendSpekeStartRequest failed create json error");
        if (dataJosn != nullptr) delete dataJosn;
        return ReturnCode::FAILED;
    }
    VersionInfo versionInfo = GetVersionInfo();
    std::map<std::string, std::string> versionInfoMap = versionInfo.GetJsonVersionInfo();
    IotcJsonObject* versionInfoJson = IotcJsonObject::CreateObject();
    if (versionInfoJson == nullptr || versionInfoJson->GetJsonObject() == nullptr) {
        IOTC_LOGE("SendSpekeStartRequest failed create version json error");
        if (versionInfoJson != nullptr) delete versionInfoJson;
        dataJosn->DeleteJson();
        delete dataJosn;
        return ReturnCode::FAILED;
    }
    for (auto& [key, value] : versionInfoMap) {
        versionInfoJson->AddString2Obj(key, value);
    }
    dataJosn->AddItem2Obj(CommonConstants::KEY_VERSION, *versionInfoJson);
    dataJosn->AddNumber2Obj(CommonConstants::KEY_OPERATION_CODE, OperationCode::AUTH_KEY_AGREEMENT);
    dataJosn->AddBool2Obj(CommonConstants::KEY_SUPPORT256MOD, true);
    std::string jsonStr = dataJosn->Print2String();
    dataJosn->DeleteJson();
    delete dataJosn;
    delete versionInfoJson;
    return SendPassThroughData(MessageCode::SPEKE_REQUEST, jsonStr);
}

std::vector<uint8_t> SpekeTask::GenerateProof(const std::vector<uint8_t>& beginChallenge,
    const std::vector<uint8_t>& endChallenge)
{
    IOTC_LOGI("SpekeTask::GenerateProof");
    std::vector<uint8_t> challenge = CommonUtil::ConcatenateAll({beginChallenge, endChallenge});
    std::vector<uint8_t> result = CryptoKdf::HmacSha256(hmacKey_, challenge);
    return result;
}

int32_t SpekeTask::ProcessReceived(uint16_t messageCode, const PayloadResponse* payload)
{
    IOTC_LOGI("SpekeTask::ProcessReceived messageCode: %{public}d", messageCode);
    int32_t ret = ReturnCode::FAILED;
    if (payload == nullptr) {
        ret = ReturnCode::BAD_PAYLOAD;
        if (requestCallback_ != nullptr) {
            requestCallback_->OnTaskHalted(ret);
        }
        return ret;
    }
    bool isConfirmPhase = false;
    switch (messageCode) {
        case MessageCode::SPEKE_REQUEST:
            ret = SendSpekeResponse(payload);
            break;
        case MessageCode::SPEKE_RESPONSE:
            ret = SendClientConfirm(payload);
            break;
        case MessageCode::SPEKE_CLIENT_CONFIRM:
            isConfirmPhase = true;
            ret = SendServerConfirm(payload);
            break;
        case MessageCode::SPEKE_SERVER_CONFIRM:
            isConfirmPhase = true;
            ret = VerifyServerConfirm(payload);
            break;
        case MessageCode::INFORM_MESSAGE:
            ret = HandleInformMessage(payload);
            break;
        default:
            break;
    }
    if (ret != ReturnCode::SUCCESS) {
        IOTC_LOGE("SpekeTask::ProcessReceived failed, messageCode=%{public}d ret=%{public}d",
            messageCode, ret);
        if (requestCallback_ != nullptr) {
            requestCallback_->OnTaskHalted(ret);
        }
    } else if (isConfirmPhase && taskStatus_ != nullptr && taskStatus_->IsFinished()) {
        DoStop(ReturnCode::SUCCESS);
    }
    return ret;
}

int32_t SpekeTask::SendSpekeResponse(const PayloadResponse* payload)
{
    IOTC_LOGI("SpekeTask::SendSpekeResponse");
    VersionInfo version = payload->GetVersion();
    int32_t ret = ParseAndCheckVersion(&version);
    if (ret != ReturnCode::SUCCESS) {
        return ret;
    }
    IotcJsonObject* iotJsonObj = IotcJsonObject::CreateObject();
    if (iotJsonObj == nullptr || iotJsonObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("SendSpekeResponse create root json object failed");
        if (iotJsonObj != nullptr) delete iotJsonObj;
        return ReturnCode::FAILED;
    }
    if (salt_.empty()) {
        salt_ = CryptoRandom::GenerateRandom(GlobalParams::HKDF_SALT_LENGTH);
    }
    if (selfChallenge_.empty()) {
        selfChallenge_ = CryptoRandom::GenerateRandom(GlobalParams::SPEKE_CHALLENGE_LENGTH);
    }
    ret = GenerateSpekeParams();
    if (ret != ReturnCode::SUCCESS) {
        iotJsonObj->DeleteJson();
        delete iotJsonObj;
        return ret;
    }
    iotJsonObj->AddString2Obj(CommonConstants::FIELD_CHALLENGE, CommonUtil::Uint8ArrayToHexString(selfChallenge_));
    iotJsonObj->AddString2Obj(CommonConstants::FIELD_SALT, CommonUtil::Uint8ArrayToHexString(salt_));
    iotJsonObj->AddString2Obj(CommonConstants::FIELD_ED_PUBLIC, CommonUtil::Uint8ArrayToHexString(selfPublicParam_));
    VersionInfo versionInfo = GetVersionInfo();
    std::map<std::string, std::string> versionInfoMap = versionInfo.GetJsonVersionInfo();
    IotcJsonObject* versionInfoJson = IotcJsonObject::CreateObject();
    if (versionInfoJson != nullptr && versionInfoJson->GetJsonObject() != nullptr) {
        for (auto& [key, value] : versionInfoMap) {
            versionInfoJson->AddString2Obj(key, value);
        }
        iotJsonObj->AddItem2Obj(CommonConstants::KEY_VERSION, *versionInfoJson);
    }
    std::string responseJsonStr = iotJsonObj->Print2String();
    iotJsonObj->DeleteJson();
    delete iotJsonObj;
    delete versionInfoJson;
    ret = SendPassThroughData(MessageCode::SPEKE_RESPONSE, responseJsonStr);
    return ret;
}

int32_t SpekeTask::SendClientConfirm(const PayloadResponse* payload)
{
    IOTC_LOGI("SpekeTask::SendClientConfirm");
    auto challengeIter = payload->GetChallenge();
    auto saltIter = payload->GetSalt();
    auto epkIter = payload->GetEpk();
    if (challengeIter.empty() || saltIter.empty() || epkIter.empty()) {
        IOTC_LOGE("SpekeTask::SendClientConfirm challenge or salt or epk empty");
        return ReturnCode::BAD_PAYLOAD;
    }
    peerChallenge_ = CommonUtil::ToBytesFromHex(challengeIter);
    salt_ = CommonUtil::ToBytesFromHex(saltIter);
    peerPublicParam_ = CommonUtil::ToBytesFromHex(epkIter);

    VersionInfo version = payload->GetVersion();
    int32_t ret = DetermineVersion(&version);
    if (ret != ReturnCode::SUCCESS) {
        return ret;
    }

    if (GetNegotiatedProtocol() == CommonConstants::PROTOCOL_VERSION_V2) {
        spekeUtil_.SetSpekeType(SpekeType::SPEKE_EC);
    } else if (peerPublicParam_.size() <= GlobalParams::SPEKE_PUBLIC_LENGTH_256_MOD) {
        spekeUtil_.SetSpekeType(SpekeType::SPEKE_256);
    } else if (peerPublicParam_.size() <= GlobalParams::SPEKE_PUBLIC_LENGTH_384_MOD) {
        spekeUtil_.SetSpekeType(SpekeType::SPEKE_384);
    } else {
        IOTC_LOGE("SpekeTask::SendClientConfirm peer public param invalid");
        return ReturnCode::BAD_PAYLOAD;
    }
    IotcJsonObject* clientConfirmData = IotcJsonObject::CreateObject();
    if (clientConfirmData == nullptr || clientConfirmData->GetJsonObject() == nullptr) {
        IOTC_LOGE("SpekeTask::SendClientConfirm create clientConfirmData failed");
        if (clientConfirmData != nullptr) delete clientConfirmData;
        return ReturnCode::FAILED;
    }
    selfChallenge_ = CryptoRandom::GenerateRandom(GlobalParams::SPEKE_CHALLENGE_LENGTH);
    ret = GenerateSpekeParams();
    if (ret != ReturnCode::SUCCESS) {
        clientConfirmData->DeleteJson();
        delete clientConfirmData;
        return ret;
    }
    ret = GenerateSessionKey();
    if (ret != ReturnCode::SUCCESS) {
        clientConfirmData->DeleteJson();
        delete clientConfirmData;
        return ret;
    }
    std::vector<uint8_t> clientProof = GenerateProof(selfChallenge_, peerChallenge_);
    if (clientProof.empty()) {
        IOTC_LOGE("SpekeTask::SendClientConfirm create clientProof empty");
        clientConfirmData->DeleteJson();
        delete clientConfirmData;
        return ReturnCode::FAILED;
    }
    clientConfirmData->AddString2Obj(CommonConstants::FIELD_CHALLENGE, CommonUtil::Uint8ArrayToHexString(selfChallenge_));
    clientConfirmData->AddString2Obj(CommonConstants::FIELD_ED_PUBLIC, CommonUtil::Uint8ArrayToHexString(selfPublicParam_));
    clientConfirmData->AddString2Obj(CommonConstants::FIELD_CONFIG_DATA, CommonUtil::Uint8ArrayToHexString(clientProof));
    std::string confirmDataStr = clientConfirmData->Print2String();
    clientConfirmData->DeleteJson();
    delete clientConfirmData;
    ret = SendPassThroughData(MessageCode::SPEKE_CLIENT_CONFIRM, confirmDataStr);
    return ret;
}

int32_t SpekeTask::SendServerConfirm(const PayloadResponse* payload)
{
    IOTC_LOGI("SpekeTask::SendServerConfirm");
    auto challengeIter = payload->GetChallenge();
    auto configDataIter = payload->GetKcfData();
    auto saltIter = payload->GetSalt();
    auto epkIter = payload->GetEpk();
    if (challengeIter.empty() || saltIter.empty() || epkIter.empty()) {
        IOTC_LOGE("SpekeTask::SendServerConfirm challenge or salt or epk empty");
        return ReturnCode::BAD_PAYLOAD;
    }
    std::vector<uint8_t> clientProof = CommonUtil::ToBytesFromHex(configDataIter);
    peerChallenge_ = CommonUtil::ToBytesFromHex(challengeIter);
    peerPublicParam_ = CommonUtil::ToBytesFromHex(epkIter);

    IotcJsonObject* serverConfirmData = IotcJsonObject::CreateObject();
    if (serverConfirmData == nullptr || serverConfirmData->GetJsonObject() == nullptr) {
        IOTC_LOGE("SpekeTask::SendServerConfirm create serverConfirmData failed");
        if (serverConfirmData != nullptr) delete serverConfirmData;
        return ReturnCode::FAILED;
    }
    int32_t ret = GenerateSessionKey();
    if (ret != ReturnCode::SUCCESS) {
        serverConfirmData->DeleteJson();
        delete serverConfirmData;
        return ret;
    }
    ret = VerifyProof(clientProof);
    if (ret != ReturnCode::SUCCESS) {
        serverConfirmData->DeleteJson();
        delete serverConfirmData;
        return ret;
    }
    ret = GenerateOutputKey();
    if (ret != ReturnCode::SUCCESS) {
        serverConfirmData->DeleteJson();
        delete serverConfirmData;
        return ret;
    }
    std::vector<uint8_t> serverProof = GenerateProof(selfChallenge_, peerChallenge_);
    if (serverProof.empty()) {
        serverConfirmData->DeleteJson();
        delete serverConfirmData;
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    serverConfirmData->AddString2Obj(CommonConstants::FIELD_CONFIG_DATA, CommonUtil::Uint8ArrayToHexString(serverProof));
    std::string confirmDataStr = serverConfirmData->Print2String();
    serverConfirmData->DeleteJson();
    delete serverConfirmData;
    ret = SendPassThroughData(MessageCode::SPEKE_SERVER_CONFIRM, confirmDataStr);
    selfChallenge_ = CommonUtil::ConcatenateAll({selfChallenge_, peerChallenge_});
    return ret;
}

int32_t SpekeTask::VerifyServerConfirm(const PayloadResponse* payload)
{
    IOTC_LOGI("SpekeTask::VerifyServerConfirm");
    auto configDataIter = payload->GetKcfData();
    if (configDataIter.empty()) {
        IOTC_LOGE("SpekeTask::VerifyServerConfirm kcfData empty");
        return ReturnCode::BAD_PAYLOAD;
    }
    std::vector<uint8_t> serverProof = CommonUtil::ToBytesFromHex(configDataIter);
    int32_t ret = VerifyProof(serverProof);
    if(ret != ReturnCode::SUCCESS) {
        return ret;
    }
    ret = GenerateOutputKey();
    if(ret != ReturnCode::SUCCESS) {
        return ret;
    }
    selfChallenge_ = CommonUtil::ConcatenateAll({selfChallenge_, peerChallenge_});
    if (taskStatus_ != nullptr) {
        taskStatus_->NextStatus();
    }
    return ReturnCode::SUCCESS;
}

int32_t SpekeTask::VerifyProof(const std::vector<uint8_t>& proof)
{
    IOTC_LOGI("SpekeTask::VerifyProof");
    if (proof.empty() || peerChallenge_.empty() || selfChallenge_.empty()) {
        IOTC_LOGE("SpekeTask::VerifyProof invalid param");
        return ReturnCode::FAILED;
    }
    std::vector<uint8_t> recoveredProof = GenerateProof(peerChallenge_, selfChallenge_);
    if (recoveredProof.empty()) {
        IOTC_LOGE("SpekeTask::VerifyProof generate proof failed");
        return ReturnCode::FAILED;
    }
    bool isMatch = (recoveredProof == proof);
    if (!isMatch) {
        IOTC_LOGE("SpekeTask::VerifyProof mismatch");
        return ReturnCode::FAILED;
    }
    IOTC_LOGI("SpekeTask::VerifyProof match");
    return ReturnCode::SUCCESS;
}

int32_t SpekeTask::GenerateSpekeParamsEc()
{
    std::vector<uint8_t> secret = spekeUtil_.DeriveBaseSecretV2(CommonUtil::StringToBytes(pin_),
        salt_, GlobalParams::PAKE_PBKDF2_DEFAULT_ITER);
    if (secret.empty()) {
        IOTC_LOGE("GenerateSpekeParamsEc derive secret failed");
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    std::vector<uint8_t> base = spekeUtil_.ComputeSharedBase(secret);
    if (base.empty()) {
        IOTC_LOGE("GenerateSpekeParamsEc computeSharedBase failed");
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    selfPrivateParam_ = IotcX25519::GeneratePrivateKey();
    if (selfPrivateParam_.empty()) {
        IOTC_LOGE("GenerateSpekeParamsEc gen private key failed");
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    selfPublicParam_ = spekeUtil_.ComputePublicParameter(base, selfPrivateParam_);
    if (selfPublicParam_.empty()) {
        IOTC_LOGE("GenerateSpekeParamsEc ComputePublicParameter failed");
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    return ReturnCode::SUCCESS;
}

int32_t SpekeTask::GenerateSpekeParamsDl()
{
    uint32_t secretLen = GlobalParams::SPEKE_SECRET_LENGTH;
    std::vector<uint8_t> secret = CryptoKdf::HkdfSha256(CommonUtil::StringToBytes(pin_),
        salt_, CommonUtil::StringToBytes(CommonConstants::BASE_INFO), secretLen);
    if (secret.empty()) {
        IOTC_LOGE("GenerateSpekeParamsDl derive secret failed");
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    std::vector<uint8_t> base = spekeUtil_.ComputeSharedBase(secret);
    if (base.empty()) {
        IOTC_LOGE("GenerateSpekeParamsDl computeSharedBase failed");
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    int32_t privateParamLen = spekeUtil_.GetPrivateParamLen();
    selfPrivateParam_ = CryptoRandom::GenerateRandom(privateParamLen);
    if (selfPrivateParam_.empty()) {
        IOTC_LOGE("GenerateSpekeParamsDl gen private key failed");
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    selfPublicParam_ = spekeUtil_.ComputePublicParameter(base, selfPrivateParam_);
    if (selfPublicParam_.empty()) {
        IOTC_LOGE("GenerateSpekeParamsDl ComputePublicParameter failed");
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    return ReturnCode::SUCCESS;
}

int32_t SpekeTask::GenerateSpekeParams()
{
    IOTC_LOGI("SpekeTask::GenerateSpekeParams");
    if (pin_.empty()) {
        IOTC_LOGE("SpekeTask::GenerateSpekeParams PIN is empty");
        return ReturnCode::FAILED;
    }
    if (spekeUtil_.GetSpekeType() == SpekeType::SPEKE_EC) {
        return GenerateSpekeParamsEc();
    }
    return GenerateSpekeParamsDl();
}

int32_t SpekeTask::GenerateSessionKeyEc()
{
    std::vector<uint8_t> sharedSecret = spekeUtil_.ComputeSharedKey(selfPrivateParam_, peerPublicParam_);
    if (sharedSecret.empty()) {
        IOTC_LOGE("GenerateSessionKeyEc compute shared failed");
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    std::vector<uint8_t> info = CommonUtil::StringToBytes(CommonConstants::SESSION_INFO_V2);
    uint32_t keyLen = GlobalParams::SESSION_KEY_LENGTH + GlobalParams::SESSION_KEY_LENGTH;
    std::vector<uint8_t> tempKey = spekeUtil_.DeriveSessionKey(sharedSecret, salt_, info, keyLen);
    if (tempKey.empty() || tempKey.size() < GlobalParams::SESSION_KEY_LENGTH) {
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    sessionKey_.assign(tempKey.begin(), tempKey.begin() + GlobalParams::SESSION_KEY_LENGTH);
    hmacKey_.assign(tempKey.begin() + GlobalParams::SESSION_KEY_LENGTH, tempKey.end());
    return ReturnCode::SUCCESS;
}

int32_t SpekeTask::GenerateSessionKeyDl()
{
    std::vector<uint8_t> sharedSecret = spekeUtil_.ComputeSharedKey(selfPrivateParam_, peerPublicParam_);
    if (sharedSecret.empty()) {
        IOTC_LOGE("GenerateSessionKeyDl compute shared failed");
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    std::vector<uint8_t> info = CommonUtil::StringToBytes(CommonConstants::SESSION_INFO);
    uint32_t keyLen = GlobalParams::SESSION_KEY_LENGTH + GlobalParams::SESSION_KEY_LENGTH;
    std::vector<uint8_t> tempKey = CryptoKdf::HkdfSha256(sharedSecret, salt_, info, keyLen);
    if (tempKey.empty() || tempKey.size() < GlobalParams::SESSION_KEY_LENGTH) {
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    sessionKey_.assign(tempKey.begin(), tempKey.begin() + GlobalParams::SESSION_KEY_LENGTH);
    hmacKey_.assign(tempKey.begin() + GlobalParams::SESSION_KEY_LENGTH, tempKey.end());
    return ReturnCode::SUCCESS;
}

int32_t SpekeTask::GenerateSessionKey()
{
    IOTC_LOGI("SpekeTask::GenerateSessionKey");
    if (spekeUtil_.GetSpekeType() == SpekeType::SPEKE_EC) {
        return GenerateSessionKeyEc();
    }
    return GenerateSessionKeyDl();
}

int32_t SpekeTask::GenerateOutputKeyEc()
{
    if (returnKeyLen_ == 0) {
        IOTC_LOGE("GenerateOutputKeyEc return key length invalid: %{public}d", returnKeyLen_);
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    std::vector<uint8_t> returnKeyInfo = CommonUtil::StringToUint8Array(CommonConstants::RETURN_KEY_INFO_V2);
    sessionKey_ = CryptoKdf::HkdfSha256(sessionKey_, salt_, returnKeyInfo, returnKeyLen_);
    return ReturnCode::SUCCESS;
}

int32_t SpekeTask::GenerateOutputKeyDl()
{
    if (returnKeyLen_ == 0) {
        IOTC_LOGE("GenerateOutputKeyDl return key length invalid: %{public}d", returnKeyLen_);
        return ReturnCode::ALGORITHM_UNSUPPORTED;
    }
    std::vector<uint8_t> returnKeyInfo = CommonUtil::StringToUint8Array(CommonConstants::RETURN_KEY_INFO);
    sessionKey_ = CryptoKdf::HkdfSha256(sessionKey_, salt_, returnKeyInfo, returnKeyLen_);
    return ReturnCode::SUCCESS;
}

int32_t SpekeTask::GenerateOutputKey()
{
    IOTC_LOGI("SpekeTask::GenerateOutputKey");
    if (spekeUtil_.GetSpekeType() == SpekeType::SPEKE_EC) {
        return GenerateOutputKeyEc();
    }
    return GenerateOutputKeyDl();
}

} // namespace IotcManagement
} // namespace OHOS