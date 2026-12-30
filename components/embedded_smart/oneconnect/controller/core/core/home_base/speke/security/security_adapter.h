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

#ifndef SECURITY_ADAPTER_H
#define SECURITY_ADAPTER_H

#include <string>
#include <map>
#include <memory>
#include <functional>
#include "iotc_constants.h"
#include "identity_info.h"
#include "message_config.h"
#include "speke_negotiate_callback.h"
#include "return_code.h"
#include "operation_parameter.h"
#include "auth_callback_methods.h"
#include "iotc_json_object.h"

namespace OHOS {
namespace IotcManagement {

class SecurityAdapter {
public:
    static SecurityAdapter& GetInstance();

    static std::string GenerateSessionId();

    std::string GetPinCode(const std::string& sessionId);

    bool Init(std::shared_ptr<IdentityInfo> identityInfo, std::shared_ptr<MessageConfig> messageConfig);

    std::string ClientNegotiateSpeke(const std::string& pinCode, IdentityInfo* peerIdentityInfo,
        std::shared_ptr<SpekeNegotiateCallback> callback,
        uint32_t protocolVersion = CommonConstants::PROTOCOL_VERSION_V1);

    void ProcessReceivedMsg(const std::string& request, IdentityInfo* peerIdentityInfo,
        uint32_t protocolVersion = CommonConstants::PROTOCOL_VERSION_V1);

    int32_t CancelRequest(const std::string& sessionId);

    int32_t GetSessionKeyWithPin(std::shared_ptr<OperationParameter> operationParams,
        const std::string& pinCode, int32_t keyLength);

    int32_t ProcessReceivedData(std::shared_ptr<OperationParameter> operationParams,
        const std::string& receivedData);

    void Destroy();

    void Clear();

    std::shared_ptr<MessageConfig> GetMessageConfig();

    std::shared_ptr<IdentityInfo> GetLocalIdentityInfo();

private:
    SecurityAdapter();
    ~SecurityAdapter() = default;

    bool IsInit(SpekeNegotiateCallback* callback) const;

    static constexpr uint32_t SESSION_ID_SIZE = 16;

    bool isInit_;
    std::shared_ptr<IdentityInfo> localIdentityInfo_;
    std::shared_ptr<MessageConfig> messageConfig_;
    std::map<std::string, std::string> pinCodeMap_;
    std::shared_ptr<SpekeNegotiateCallback> emptyCallback_ = std::make_shared<SpekeNegotiateCallbackEmpty>();
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SECURITY_ADAPTER_H