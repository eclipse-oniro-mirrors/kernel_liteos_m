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

#ifndef SECURITY_SESSION_MANAGER_H
#define SECURITY_SESSION_MANAGER_H

#include <vector>
#include <cstdint>
#include <string>
#include <memory>
#include "coap_session_entity.h"
#include "speke_message_hmacor.h"

namespace OHOS {
namespace IotcManagement {

enum class SecurityType {
    TYPE_CBC,
    TYPE_GCM
};

class SecuritySessionManager : public SpekeMessageHmacor {
public:
    static constexpr uint32_t DEFAULT_SESSION_LEN = 8;

    SecuritySessionManager(std::shared_ptr<CoapSessionEntity> entity, SecurityType type,
        uint32_t sessionLen = DEFAULT_SESSION_LEN);
    ~SecuritySessionManager() = default;

    bool Init();

    std::vector<uint8_t> Hmac(const std::vector<uint8_t>& data) override;

    void Clear() override;

    std::vector<uint8_t> EncryptDataByGcm(const std::string& data, const std::string& aad);

    std::string DecryptDataByGcm(const std::vector<uint8_t>& data, const std::string& aad);

protected:
    bool GenerateKeyByAuthCode(std::shared_ptr<CoapSessionEntity> entity);

    std::vector<uint8_t> GenerateSalt(std::shared_ptr<CoapSessionEntity> entity);

    bool GetKeyByHiChain(std::shared_ptr<CoapSessionEntity> entity);

    SecurityType mType_;
    std::vector<uint8_t> mSessionId_;
    std::shared_ptr<CoapSessionEntity> mEntity_;
    std::vector<uint8_t> mPskKey_;
    std::vector<uint8_t> mHmacDigest_;
    uint32_t mIvLenGcm_;
    uint32_t mSessionLen_;

    static constexpr uint32_t SN_LEN = 16;
    static constexpr uint32_t CBC_SECURITY_DERIVE_KEY = 32;
    static constexpr uint32_t COAP_SECURITY_DERIVE_ITERATOR_COUNT = 1;
    static constexpr uint32_t DIGEST_LEN = 32;
    static constexpr int32_t DEFAULT_POSITION = 0;
    static constexpr int32_t DEFAULT_SRC_POSITION = 0;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SECURITY_SESSION_MANAGER_H
