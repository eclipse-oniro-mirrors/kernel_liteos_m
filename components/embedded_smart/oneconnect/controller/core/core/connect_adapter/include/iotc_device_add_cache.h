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

#ifndef IOTC_DEVICE_ADD_CACHE_H
#define IOTC_DEVICE_ADD_CACHE_H

#include <string>
#include <map>
#include <vector>
#include <mutex>
#include "iotc_management.h"
#include "iotc_management_device.h"

namespace OHOS {
namespace IotcManagement {

class IotDeviceAddCache {
public:
    static IotDeviceAddCache& GetInstance();

    bool GetIotDeviceInfoFromCache(const std::string& udid, DeviceInfo& deviceInfo);
    void SetIotDeviceInfoToCache(const std::string& udid, const DeviceInfo& deviceInfo);
    void LoadToCache(const std::vector<DeviceInfo>& scanResultList);
    bool IsDeviceInfoInCache(const DeviceInfo& deviceInfo) const;
    bool UpdateIfBetterCandidate(const DeviceInfo& deviceInfo);
    void ClearCache();

private:
    IotDeviceAddCache() = default;
    ~IotDeviceAddCache() = default;

    IotDeviceAddCache(const IotDeviceAddCache&) = delete;
    IotDeviceAddCache& operator=(const IotDeviceAddCache&) = delete;

    mutable std::mutex mutex_;
    std::map<std::string, DeviceInfo> deviceInfoMap_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_DEVICE_ADD_CACHE_H
