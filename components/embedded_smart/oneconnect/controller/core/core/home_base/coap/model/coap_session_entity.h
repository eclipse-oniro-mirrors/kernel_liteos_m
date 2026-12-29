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

#ifndef COAP_SESSION_ENTITY_H
#define COAP_SESSION_ENTITY_H

#include <string>
#include <vector>
#include <cstdint>

namespace OHOS {
namespace IotcManagement {

class CoapSessionEntity {
public:
    CoapSessionEntity() = default;
    ~CoapSessionEntity() = default;

    std::string GetRandomNumberOne() const;
    void SetRandomNumberOne(const std::string& randomNumberOne);

    std::string GetRandomNumberTwo() const;
    void SetRandomNumberTwo(const std::string& randomNumberTwo);

    std::string GetSessionId() const;
    void SetSessionId(const std::string& sessionId);

    int32_t GetSequence() const;
    void SetSequence(int32_t sequence);

    int32_t GetDeviceSequence() const;
    void SetDeviceSequence(int32_t deviceSequence);

    std::string GetAuthCode() const;
    void SetAuthCode(const std::string& authCode);

    std::vector<uint8_t> GetHichainSecret() const;
    void SetHichainSecret(const std::vector<uint8_t>& hichainSecret);

    int32_t GetDeviceVersion() const;
    void SetDeviceVersion(int32_t deviceVersion);

    bool Deserialize(const std::string& buf);

private:
    std::string randomNumberOne_;
    std::string randomNumberTwo_;
    std::string sessionId_;
    int32_t sequence_ = -1;
    int32_t deviceSequence_ = -1;
    std::string authCode_;
    std::vector<uint8_t> hichainSecret_;
    int32_t deviceVersion_ = -1;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // COAP_SESSION_ENTITY_H
