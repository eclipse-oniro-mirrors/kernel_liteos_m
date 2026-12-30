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

#include <limits>
#include <memory>
#include "iot_coap_session_entity.h"
#include "iotc_log.h"
#include "iotc_json_object.h"
#include "common_util.h"

namespace OHOS {
namespace IotcManagement {

IotCoapSessionEntity::IotCoapSessionEntity()
{
    lastReportSeq_ = -1;
    sessionCreateTime_ = 0;
}

bool IotCoapSessionEntity::IsSessionReusable() const
{
    // sessionCreateTime_ == 0 is the default value for a newly allocated entity.
    // Treat it as invalid instead of relying only on elapsed time: before wall-clock
    // synchronization, time(nullptr) can also be close to zero.
    if (GetSessionId().empty() || GetAuthCode().empty() || sessionCreateTime_ <= 0) {
        return false;
    }
    return !IsSessionKeyExpired();
}

bool IotCoapSessionEntity::IsSessionKeyExpired() const
{
    if (GetSessionId().empty() || sessionCreateTime_ <= 0) {
        return true;
    }
    int64_t currentTime = static_cast<int64_t>(time(nullptr)) * 1000;
    int64_t duration = currentTime - sessionCreateTime_;
    // Do not reuse a persisted security session when the wall clock moved backward.
    if (duration < 0 || duration >= SESSION_EXPIRE_TIME) {
        return true;
    }
    return false;
}

bool IotCoapSessionEntity::IsReportData(const std::string& data)
{
    if (data.empty()) {
        return false;
    }

    IotcJsonObject* jsonObj = IotcJsonObject::Parse(data);
    if (jsonObj == nullptr) {
        return false;
    }

    int32_t seq = jsonObj->GetNumber("seq", -1);
    std::string reportId = jsonObj->GetString("reportId");
    jsonObj->DeleteJson();
    delete jsonObj;

    if (!reportId.empty()) {
        if (lastReportIds_.find(reportId) != lastReportIds_.end()) {
            return false;
        }
        lastReportIds_.insert(reportId);
        if (lastReportIds_.size() > MAX_REPORT_ID_CACHE) {
            lastReportIds_.erase(lastReportIds_.begin());
        }
        return true;
    }

    if (seq < 0) {
        return false;
    }

    constexpr int32_t wrapWindow = 1024;
    bool isNewSeq = seq > lastReportSeq_ ||
        (lastReportSeq_ > (std::numeric_limits<int32_t>::max() - wrapWindow) && seq < wrapWindow);
    if (isNewSeq) {
        lastReportSeq_ = seq;
        return true;
    }
    return false;
}

int32_t IotCoapSessionEntity::IncrementAndGet()
{
    int32_t currentSeq = GetSequence();
    int32_t newSeq = (currentSeq + 1) % INT32_MAX;
    SetSequence(newSeq);
    return newSeq;
}

void IotCoapSessionEntity::InitSerializedData(std::shared_ptr<IotCoapSessionEntity> session)
{
    if (!session) {
        IOTC_LOGW("IotCoapSessionEntity::InitSerializedData session is null");
        return;
    }

    lastReportSeq_ = session->lastReportSeq_;
    sessionCreateTime_ = session->sessionCreateTime_;
    SetRandomNumberOne(session->GetRandomNumberOne());
    SetRandomNumberTwo(session->GetRandomNumberTwo());
    SetSessionId(session->GetSessionId());
    SetSequence(session->GetSequence());
    SetDeviceSequence(session->GetDeviceSequence());
    SetAuthCode(session->GetAuthCode());
    SetHichainSecret(session->GetHichainSecret());
    SetDeviceVersion(session->GetDeviceVersion());
}

void IotCoapSessionEntity::SetSessionCreateTime(int64_t sessionCreateTime)
{
    sessionCreateTime_ = sessionCreateTime;
}

int64_t IotCoapSessionEntity::GetSessionCreateTime() const
{
    return sessionCreateTime_;
}

std::string IotCoapSessionEntity::Serialize() const
{
    IotcJsonObject* rootJson = IotcJsonObject::CreateObject();
    if (rootJson == nullptr || rootJson->GetJsonObject() == nullptr) {
        IOTC_LOGE("create json object fail");
        return "";
    }

    rootJson->AddString2Obj("randomNumberOne", GetRandomNumberOne());
    rootJson->AddString2Obj("randomNumberTwo", GetRandomNumberTwo());
    rootJson->AddString2Obj("sessionId", GetSessionId());
    rootJson->AddNumber2Obj("sequence", GetSequence());
    rootJson->AddNumber2Obj("deviceSequence", GetDeviceSequence());
    rootJson->AddString2Obj("authCode", GetAuthCode());
    rootJson->AddNumber2Obj("deviceVersion", GetDeviceVersion());
    rootJson->AddNumber2Obj("sessionCreateTime", sessionCreateTime_);

    auto hichainSecret = GetHichainSecret();
    if (!hichainSecret.empty()) {
        rootJson->AddString2Obj("hichainSecret", CommonUtil::ToHexString(hichainSecret));
    }

    std::string jsonStr = rootJson->Print2String();
    rootJson->DeleteJson();
    delete rootJson;
    return jsonStr;
}

bool IotCoapSessionEntity::Deserialize(const std::string& buf)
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

    SetRandomNumberOne(rootJson->GetString("randomNumberOne"));
    SetRandomNumberTwo(rootJson->GetString("randomNumberTwo"));
    SetSessionId(rootJson->GetString("sessionId"));
    SetSequence(rootJson->GetNumber("sequence", -1));
    SetDeviceSequence(rootJson->GetNumber("deviceSequence", -1));
    SetAuthCode(rootJson->GetString("authCode"));
    SetDeviceVersion(rootJson->GetNumber("deviceVersion", -1));
    sessionCreateTime_ = rootJson->GetNumber("sessionCreateTime", 0);

    std::string hichainSecretHex = rootJson->GetString("hichainSecret");
    if (!hichainSecretHex.empty()) {
        SetHichainSecret(CommonUtil::ToBytesFromHex(hichainSecretHex));
    }

    rootJson->DeleteJson();
    delete rootJson;
    return true;
}

} // namespace IotcManagement
} // namespace OHOS
