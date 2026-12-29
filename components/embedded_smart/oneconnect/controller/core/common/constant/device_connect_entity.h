/*
 * Copyright (c) 2025-2025 Huawei Device Co., Ltd.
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

#ifndef DEVICE_CONNECT_ENTITY_H
#define DEVICE_CONNECT_ENTITY_H

#include <string>
#include <map>

namespace OHOS {
namespace IotcManagement {

struct IotAuthEntity {
    std::string authCodeId;
    std::string authCode;
    std::string uidHash;
    std::string devId;
    std::string authType;
    std::string authParam;

    IotAuthEntity()
        : authCodeId(""), authCode(""), uidHash(""), devId(""), authType(""), authParam("") {}
};

struct IotCustomInfoParam {
    std::string udid;
    int32_t connectType;
    std::string serviceName;
    std::string body;
    std::string pinCode;
    IotAuthEntity authInfo {};

    IotCustomInfoParam()
        : connectType(-1) {}
};

struct WifiConfigNetParam {
    std::string udid;
    int32_t connectType;
    std::string pinCode;
    std::string wifiSsid;
    std::string wifiPwd;
    IotAuthEntity authInfo {};

    WifiConfigNetParam()
        : connectType(-1) {}
};

} // namespace IotcManagement
} // namespace OHOS

#endif // DEVICE_CONNECT_ENTITY_H
