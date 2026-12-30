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

#ifndef COAP_DEVICE_SCAN_MANAGER_H
#define COAP_DEVICE_SCAN_MANAGER_H

#include <string>
#include <memory>
#include "iotc_management_callback.h"
#include "iotc_management.h"
#include "base_entity_model.h"
namespace OHOS {
namespace IotcManagement {

enum class CoapScanType : uint32_t {
    CLOUDSETUP_5683      = 1,
    HOMECENTER_5685      = 1 << 1,
    SUB_BROADCAST_5683   = 1 << 2,
    BROADCAST_5683       = 1 << 3,
    OH_CLOUDSETUP_5683   = 1 << 8,
    OH_LOCALCTROL_5686   = 1 << 9,
};

class CoapDeviceScanManager : public std::enable_shared_from_this<CoapDeviceScanManager> {
public:
    CoapDeviceScanManager();
    ~CoapDeviceScanManager();

    void StartScanCoapDevice(uint32_t scanType, std::shared_ptr<DeviceScanCallback> callback);
    void StopScan();

private:
    void Scan(uint32_t scanType, std::shared_ptr<OneDeviceScanCallback> callback);

    void ScanOhCoapDevice(std::shared_ptr<OneDeviceScanCallback> callback);

    void ScanOhLocalControlCoapDevice(std::shared_ptr<OneDeviceScanCallback> callback);

    void ParseToIotDeviceInfo(std::shared_ptr<BaseEntityModel> response, DeviceInfo& iotDeviceInfo);
};

} // namespace IotcManagement
} // namespace OHOS

#endif // COAP_DEVICE_SCAN_MANAGER_H
