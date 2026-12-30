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

#ifndef SPEKE_REQUEST_H
#define SPEKE_REQUEST_H

#include <string>
#include <vector>
#include <cstdint>
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

enum class SpekeRequestType : int32_t {
    ADAPTER_BLE = 0,
    ADAPTER_COAP = 1
};

class SpekeRequest {
public:
    SpekeRequest();
    virtual ~SpekeRequest() = default;

    virtual SpekeRequestType GetType() const = 0;

    int32_t GetStrategy() const;

    std::string GetDeviceId() const;
    void SetDeviceId(const std::string& deviceId);

    std::string GetPinCode() const;
    void SetPinCode(const std::string& pinCode);

    int32_t GetProtocolType() const;
    void SetProtocolType(int32_t protocolType);

    /**
     * @brief 广播协议版本号 (PROTOCOL_VERSION_V1=DL, PROTOCOL_VERSION_V2=EC)。
     *        默认 V1 以保持向后兼容。
     */
    uint32_t GetProtocolVersion() const;
    void SetProtocolVersion(uint32_t protocolVersion);

private:
    std::string deviceId_;
    std::string pinCode_;
    int32_t protocolType_;
    uint32_t protocolVersion_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SPEKE_REQUEST_H
