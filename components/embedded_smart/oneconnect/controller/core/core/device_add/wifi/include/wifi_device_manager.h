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

/*
 * 移植适配（见 docs/porting-notes.md）：上游此头文件还声明 ScanWifiDevice
 * （softAP 扫描，依赖 AddSoftApScanManager 与 wifi_lite）。本仓库不搬 softAP
 * 扫描（摄像头自行接入家庭网络，控制中枢不给设备配网），只保留 CoAP
 * 扫描链路的编排：重试计数、间隔定时器、收尾通知。类名与文件名保留上游
 * 原名，便于逐文件比对。
 */

#ifndef WIFI_DEVICE_MANAGER_H
#define WIFI_DEVICE_MANAGER_H

#include <string>
#include <vector>
#include <mutex>
#include <atomic>
#include <memory>
#include "iotc_management_callback.h"
#include "coap_device_scan_manager.h"
#include "device_scan_entity.h"
#include "iotc_constants.h"
#include "iotc_management.h"
#include "interval_timer.h"

namespace OHOS {
namespace IotcManagement {

class WifiDeviceManager {
public:
    static WifiDeviceManager& GetInstance();

    void ScanCoapDevice(const DeviceScanEntity& entity, std::shared_ptr<DeviceScanCallback> callback);
    void StopScan();

private:
    WifiDeviceManager();
    ~WifiDeviceManager();

    WifiDeviceManager(const WifiDeviceManager&) = delete;
    WifiDeviceManager& operator=(const WifiDeviceManager&) = delete;

    void ClearCoapIntervalId();

    int32_t coapScanCount_;
    IntervalId coapIntervalId_;
    std::atomic<bool> isCoapScanning_;
    std::mutex coapMutex_;
    std::shared_ptr<CoapDeviceScanManager> coapDeviceScanManager_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // WIFI_DEVICE_MANAGER_H
