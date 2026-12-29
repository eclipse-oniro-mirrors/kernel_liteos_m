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

#ifndef IOT_DEVICE_INFO_MANAGER_H
#define IOT_DEVICE_INFO_MANAGER_H

#include <string>
#include <memory>
#include <vector>
#include "iot_deviceInfo_table.h"

namespace OHOS {
namespace IotcManagement {

class IotDeviceInfoManager {
public:
    static std::shared_ptr<IotDeviceInfoTable> GetIotDeviceInfoFromDB(const std::string& deviceId);

    static int32_t UpdateDeviceInfo(const IotDeviceInfoTable& iotDevTable);

    static std::vector<std::shared_ptr<IotDeviceInfoTable>> QueryAllDevice();

    static void DeleteAll();

    static void DeleteAuthCode(const std::string& deviceId);
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOT_DEVICE_INFO_MANAGER_H