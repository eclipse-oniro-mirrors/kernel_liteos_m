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

#ifndef IOT_SECURITY_MANAGER_H
#define IOT_SECURITY_MANAGER_H

#include <vector>
#include <cstdint>
#include <string>
#include <memory>
#include "security_session_manager.h"
#include "speke_message_cryptor.h"

namespace OHOS {
namespace IotcManagement {

class IotSecurityManager : public SecuritySessionManager, public SpekeMessageCryptor {
public:
    IotSecurityManager(std::shared_ptr<CoapSessionEntity> entity, SecurityType type);
    ~IotSecurityManager() = default;

    std::vector<uint8_t> EncryptData(const std::vector<uint8_t>& data) override;

    std::vector<uint8_t> DecryptData(const std::vector<uint8_t>& data) override;

    void Clear() override;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOT_SECURITY_MANAGER_H