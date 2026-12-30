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

#ifndef DEVICE_ADD_IMPL_H
#define DEVICE_ADD_IMPL_H

#include <string>
#include <memory>
#include "device_scan_entity.h"
/* 移植适配：CoAP 扫描链路的门控从 IOTC_WIFI_SUPPORT 挪到 IOTC_COAP_SUPPORT
 * （见 device_add_impl.cpp 文件头注释）。 */
#if defined(IOTC_WIFI_SUPPORT) || defined(IOTC_COAP_SUPPORT)
#include "wifi_device_manager.h"
#endif
#include "iotc_management_callback.h"

namespace OHOS {
namespace IotcManagement {

class DeviceAddImpl {
public:
    static DeviceAddImpl& GetInstance();

    void StartDeviceScan(const DeviceScanEntity& entity, std::shared_ptr<DeviceScanCallback> callback);
    void StopDeviceScan();
    void ResetScanAdapter();

private:
    DeviceAddImpl() = default;
    ~DeviceAddImpl() = default;

    DeviceAddImpl(const DeviceAddImpl&) = delete;
    DeviceAddImpl& operator=(const DeviceAddImpl&) = delete;
    
#ifdef IOTC_WIFI_SUPPORT
    bool IsValidWifiScanParam(const DeviceScanEntity& entity);
#endif
#if defined(IOTC_WIFI_SUPPORT) || defined(IOTC_COAP_SUPPORT)
    bool IsValidCoapScanParam(const DeviceScanEntity& entity);
#endif
#ifdef IOTC_BLE_SUPPORT
    bool IsValidBleScanParam(const DeviceScanEntity& entity);
#endif

    uint32_t totalScan_{0U};
    std::shared_ptr<class ScanAdapter> scanAdapter_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // DEVICE_ADD_IMPL_H
