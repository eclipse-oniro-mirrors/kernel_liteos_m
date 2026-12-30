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

#ifndef IOTC_DEVICE_ADD_ADAPTER_H
#define IOTC_DEVICE_ADD_ADAPTER_H

#include <string>
#include <vector>
#include <memory>
#include "iotc_device_add_cache.h"
#include "iotc_management.h"
#include "iotc_management_callback.h"
#include "iotc_management_device.h"
#include "device_scan_entity.h"

namespace OHOS {
namespace IotcManagement {

namespace ScanAbility {
constexpr uint32_t BLE = 0x01;
constexpr uint32_t SOFTAP = 0x02;
constexpr uint32_t COAP = 0x04;
}

class IotDeviceAddAdapter {
public:
    static IotDeviceAddAdapter& GetInstance();

    void StartScanDevice(const DeviceScanEntity& entity, std::shared_ptr<DeviceScanCallback> callback);
    void StopScanDevice();

    static uint32_t GetPhoneAbility();
    static uint32_t GetPriority(uint32_t configType);

private:
    IotDeviceAddAdapter() = default;
    ~IotDeviceAddAdapter() = default;

    IotDeviceAddAdapter(const IotDeviceAddAdapter&) = delete;
    IotDeviceAddAdapter& operator=(const IotDeviceAddAdapter&) = delete;

    void FilterScanResult(const std::vector<DeviceInfo>& scanResultList, std::shared_ptr<DeviceScanCallback> callback);
    void StartScan(const DeviceScanEntity& entity, std::shared_ptr<DeviceScanCallback> callback);

    std::shared_ptr<DeviceScanCallback> scanCb_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_DEVICE_ADD_ADAPTER_H
