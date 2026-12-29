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

#ifndef OPERATION_PARAMETER_H
#define OPERATION_PARAMETER_H

#include <string>
#include <vector>
#include <memory>
#include <cstdint>
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

class HwDevAuthCallback {
public:
    virtual ~HwDevAuthCallback() = default;

    virtual void OnOperationFinished(const std::string& sessionId, int32_t operationCode,
        int32_t result, const std::vector<uint8_t>& returnData) = 0;

    virtual bool OnDataTransmit(const std::string& sessionId, const std::vector<uint8_t>& toPeerData) = 0;

    virtual void OnSessionKeyReturned(const std::string& sessionId, const std::vector<uint8_t>& sessionKey) = 0;
};

class OperationParameter {
public:
    explicit OperationParameter(const std::string& sessionId);

    std::string GetSessionId() const;
    void SetSessionId(const std::string& sessionId);

    std::string GetServiceType() const;
    void SetServiceType(const std::string& serviceType);

    int32_t GetSelfType() const;
    void SetSelfType(int32_t selfType);

    std::vector<uint8_t> GetSelfId() const;
    void SetSelfId(const std::vector<uint8_t>& selfId);

    int32_t GetPeerType() const;
    void SetPeerType(int32_t peerType);

    std::vector<uint8_t> GetPeerId() const;
    void SetPeerId(const std::vector<uint8_t>& peerId);

    std::shared_ptr<HwDevAuthCallback> GetCallbackHandler() const;
    void SetCallbackHandler(std::shared_ptr<HwDevAuthCallback> callbackHandler);

    uint32_t GetProtocolVersion() const;
    void SetProtocolVersion(uint32_t protocolVersion);

private:
    std::string sessionId_;
    std::string serviceType_;
    int32_t selfType_;
    std::vector<uint8_t> selfId_;
    int32_t peerType_;
    std::vector<uint8_t> peerId_;
    std::shared_ptr<HwDevAuthCallback> callbackHandler_;
    uint32_t protocolVersion_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // OPERATION_PARAMETER_H