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

#ifndef COAP_SESSION_RESPONSE_ENTITY_MODEL_H
#define COAP_SESSION_RESPONSE_ENTITY_MODEL_H

#include "base_entity_model.h"
#include <string>

namespace OHOS {
namespace IotcManagement {

class CoapSessionResponseEntityModel : public BaseEntityModel {
public:
    CoapSessionResponseEntityModel();
    ~CoapSessionResponseEntityModel() = default;

    int32_t GetErrcode() const;
    void SetErrcode(int32_t errcode);

    std::string GetSessId() const;
    void SetSessId(const std::string& sessId);

    int32_t GetModeResp() const;
    void SetModeResp(int32_t modeResp);

    std::string GetSn2() const;
    void SetSn2(const std::string& sn2);

    int32_t GetSeq() const;
    void SetSeq(int32_t seq);

    int32_t GetDtlsPort() const;
    void SetDtlsPort(int32_t dtlsPort);

    std::string GetAppIp() const;
    void SetAppIp(const std::string& appIp);

    std::string Serialize() const;
    bool Deserialize(const std::string& buf);

private:
    int32_t errcode_ = -1;
    std::string sessId_;
    int32_t modeResp_ = -1;
    std::string sn2_;
    int32_t seq_ = -1;
    int32_t dtlsPort_ = -1;
    std::string appIp_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // COAP_SESSION_RESPONSE_ENTITY_MODEL_H