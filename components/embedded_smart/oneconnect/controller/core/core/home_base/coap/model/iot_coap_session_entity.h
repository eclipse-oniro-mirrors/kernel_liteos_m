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

#ifndef IOT_COAP_SESSION_ENTITY_H
#define IOT_COAP_SESSION_ENTITY_H

#include "coap_session_entity.h"
#include <ctime>
#include <memory>
#include <set>
#include <string>

namespace OHOS {
namespace IotcManagement {

constexpr int32_t SESSION_EXPIRE_TIME = (15 * 24 - 1) * 60 * 60 * 1000;

class IotCoapSessionEntity : public CoapSessionEntity {
public:
    IotCoapSessionEntity();
    ~IotCoapSessionEntity() = default;

    // A default/deserialized partial entity must never be used as a security session.
    bool IsSessionReusable() const;

    bool IsSessionKeyExpired() const;

    bool IsReportData(const std::string& data);

    int32_t IncrementAndGet();

    void InitSerializedData(std::shared_ptr<IotCoapSessionEntity> session);

    void SetSessionCreateTime(int64_t sessionCreateTime);
    int64_t GetSessionCreateTime() const;

    std::string Serialize() const;
    bool Deserialize(const std::string& buf);

private:
    int32_t lastReportSeq_ = -1;
    static constexpr size_t MAX_REPORT_ID_CACHE = 128;
    std::set<std::string> lastReportIds_;
    int64_t sessionCreateTime_ = 0;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOT_COAP_SESSION_ENTITY_H
