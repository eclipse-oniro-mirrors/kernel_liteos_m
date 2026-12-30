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

#ifndef COAP_SESSION_INTERFACE_ENTITY_MODEL_H
#define COAP_SESSION_INTERFACE_ENTITY_MODEL_H

#include "base_entity_model.h"
#include <string>

namespace OHOS {
namespace IotcManagement {

class CoapSessionInterfaceEntityModel : public BaseEntityModel {
public:
    CoapSessionInterfaceEntityModel();
    ~CoapSessionInterfaceEntityModel() = default;

    int32_t GetType() const;
    void SetType(int32_t type);

    int32_t GetModeSupport() const;
    void SetModeSupport(int32_t modeSupport);

    std::string GetSn1() const;
    void SetSn1(const std::string& sn1);

    int32_t GetSeq() const;
    void SetSeq(int32_t seq);

    std::string GetUuid() const;
    void SetUuid(const std::string& uuid);

    std::string GetDestIp() const;
    void SetDestIp(const std::string& destIp);

    std::string Serialize() const;
    bool Deserialize(const std::string& buf);

private:
    int32_t type_ = -1;
    int32_t modeSupport_ = -1;
    std::string sn1_;
    int32_t seq_ = -1;
    std::string uuid_;
    std::string destIp_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // COAP_SESSION_INTERFACE_ENTITY_MODEL_H