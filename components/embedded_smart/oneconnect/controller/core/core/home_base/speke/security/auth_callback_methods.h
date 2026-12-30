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

#ifndef CALLBACK_METHODS_IMPL_H
#define CALLBACK_METHODS_IMPL_H

#include <string>
#include <vector>
#include <cstdint>
#include <memory>
#include "iotc_constants.h"
#include "operation_parameter.h"
#include "speke_negotiate_callback.h"
#include "confirm_params.h"

namespace OHOS {
namespace IotcManagement {

class AuthCallbackMethods : public HwDevAuthCallback {
public:
    AuthCallbackMethods(std::shared_ptr<SpekeNegotiateCallback> callback,
        uint32_t protocolVersion = CommonConstants::PROTOCOL_VERSION_V1);

    void OnOperationFinished(const std::string& sessionId, int32_t operationCode,
        int32_t result, const std::vector<uint8_t>& returnData) override;

    bool OnDataTransmit(const std::string& sessionId, const std::vector<uint8_t>& toPeerData) override;

    void OnSessionKeyReturned(const std::string& sessionId, const std::vector<uint8_t>& sessionKey) override;

    ConfirmParams OnReceiveRequest(const std::string& sessionId, int32_t operationCode);

private:
    bool IsAccept(int32_t operationCode) const;

    std::shared_ptr<SpekeNegotiateCallback> callback_;
    uint32_t protocolVersion_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // CALLBACK_METHODS_IMPL_H