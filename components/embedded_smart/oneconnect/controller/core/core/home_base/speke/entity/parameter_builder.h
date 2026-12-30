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

#ifndef PARAMETER_BUILDER_H
#define PARAMETER_BUILDER_H

#include <string>
#include <memory>
#include "operation_parameter.h"
#include "identity_info.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

class ParameterBuilder {
public:
    explicit ParameterBuilder(const std::string& sessionId);

    ParameterBuilder* SetPeerIdentityInfo(IdentityInfo* peerIdentityInfo);

    ParameterBuilder* SetCallbackMethods(std::shared_ptr<HwDevAuthCallback> callbackMethods);

    ParameterBuilder* SetLocalIdentityInfo(std::shared_ptr<IdentityInfo> localIdentityInfo);

    ParameterBuilder* SetProtocolVersion(uint32_t protocolVersion);

    OperationParameter* Build();

private:
    OperationParameter* parameter_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // PARAMETER_BUILDER_H