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

#ifndef IOT_DEVICE_INFO_CACHE_H
#define IOT_DEVICE_INFO_CACHE_H

#include <string>
#include <memory>
#include <vector>
#include <map>
#include "iot_deviceInfo_table.h"

namespace OHOS {
namespace IotcManagement {

class IotDeviceInfoCache {
public:
    static IotDeviceInfoCache& GetInstance();

    std::shared_ptr<IotDeviceInfoTable> GetIotDeviceInfo(const std::string& deviceId);

    bool UpdateDeviceInfo(const IotDeviceInfoTable& infoTable);

    bool DeleteDeviceInfo(const std::string& deviceId);

    bool RemoveDeviceCache(const std::string& deviceId);

    bool InvalidateCoapSession(const std::string& deviceId);

    void ClearExpirationSession();

    void DeleteAll();

private:
    IotDeviceInfoCache() = default;
    ~IotDeviceInfoCache() = default;

    IotDeviceInfoCache(const IotDeviceInfoCache&) = delete;
    IotDeviceInfoCache& operator=(const IotDeviceInfoCache&) = delete;

    std::map<std::string, std::shared_ptr<IotDeviceInfoTable>> deviceInfoMap_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOT_DEVICE_INFO_CACHE_H
