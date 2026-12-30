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

#include "iotc_device_add_adapter.h"
#include "device_add_api.h"
#include "iotc_log.h"
#include "iotc_constants.h"
#include "iotc_management.h"
#include "iotc_management_callback.h"

namespace OHOS {
namespace IotcManagement {

IotDeviceAddAdapter& IotDeviceAddAdapter::GetInstance()
{
    static IotDeviceAddAdapter instance;
    return instance;
}

void IotDeviceAddAdapter::StartScanDevice(const DeviceScanEntity& entity, std::shared_ptr<DeviceScanCallback> callback)
{
    IOTC_LOGI("scanDevice");
    if (!callback) {
        IOTC_LOGE("startScanDevice callback is null");
        return;
    }
    StartScan(entity, callback);
}

void IotDeviceAddAdapter::StopScanDevice()
{
    IOTC_LOGI("stopScanDevice");
    if (scanCb_) {
        scanCb_.reset();
    }
    DeviceAddApi::StopScan();
}

void IotDeviceAddAdapter::StartScan(const DeviceScanEntity& entity, std::shared_ptr<DeviceScanCallback> callback)
{
    DeviceScanCallbackImpl impl;
    impl.onDeviceDiscovered = [callback](const std::vector<DeviceInfo>& scanResult) {
        if (scanResult.empty()) {
            IOTC_LOGE("onDeviceDiscovered scanResult no data");
            return;
        }
        IotDeviceAddAdapter::GetInstance().FilterScanResult(scanResult, callback);
    };
    impl.onDeviceDiscoveryFinished = [callback]() {
        IOTC_LOGI("onDeviceDiscoveryFinished");
        callback->OnDeviceDiscoveryFinished();
    };
    impl.onFailure = [callback](int32_t errorCode, const std::string& msg) {
        IOTC_LOGE("onFailure errorCode = %d, msg=%s", errorCode, msg.c_str());
        callback->OnFailure(errorCode, msg);
    };
    scanCb_ = std::make_shared<DeviceScanCallbackImpl>(std::move(impl));
    DeviceAddApi::ScanDevice(entity, scanCb_);
}

void IotDeviceAddAdapter::FilterScanResult(const std::vector<DeviceInfo>& scanResultList, std::shared_ptr<DeviceScanCallback> callback)
{
    std::vector<DeviceInfo> filteredResult;
    std::vector<DeviceInfo> cacheResult;
    for (size_t i = 0; i < scanResultList.size(); ++i) {
        const DeviceInfo& deviceInfo = scanResultList[i];
        IOTC_LOGI("filterScanResult devInfo: %{public}s", deviceInfo.deviceModel.c_str());
        if (IotDeviceAddCache::GetInstance().IsDeviceInfoInCache(deviceInfo)) {
            if (IotDeviceAddCache::GetInstance().UpdateIfBetterCandidate(deviceInfo)) {
                IOTC_LOGI("filterScanResult better candidate updated, report again");
            } else {
                IOTC_LOGI("filterScanResult device already in cache, report to current callback");
            }
            filteredResult.push_back(deviceInfo);
            continue;
        }
        filteredResult.push_back(deviceInfo);
        cacheResult.push_back(deviceInfo);
    }

    if (!cacheResult.empty()) {
        IotDeviceAddCache::GetInstance().LoadToCache(cacheResult);
    }
    if (!filteredResult.empty()) {
        callback->OnDeviceDiscovered(filteredResult);
    }
}

uint32_t IotDeviceAddAdapter::GetPhoneAbility()
{
    uint32_t phoneAbility = 0;
    phoneAbility = phoneAbility | ScanAbility::COAP;
    phoneAbility = phoneAbility | ScanAbility::BLE;
    phoneAbility = phoneAbility | ScanAbility::SOFTAP;
    return phoneAbility;
}

uint32_t IotDeviceAddAdapter::GetPriority(uint32_t configType)
{
    if ((configType & ScanAbility::COAP) == ScanAbility::COAP) {
        return ScanAbility::COAP;
    }
    if ((configType & ScanAbility::BLE) == ScanAbility::BLE) {
        return ScanAbility::BLE;
    }
    if ((configType & ScanAbility::SOFTAP) == ScanAbility::SOFTAP) {
        return ScanAbility::SOFTAP;
    }
    return 0;
}

} // namespace IotcManagement
} // namespace OHOS
