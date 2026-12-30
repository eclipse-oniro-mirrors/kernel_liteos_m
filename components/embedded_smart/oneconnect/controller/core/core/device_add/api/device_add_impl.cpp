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

#include "device_add_impl.h"
#ifdef IOTC_BLE_SUPPORT
#include "add_ble_device_manager.h"
#endif
/* 移植适配（见 docs/porting-notes.md）：上游把 Wi-Fi（softAP）与 CoAP 扫描都挂在
 * IOTC_WIFI_SUPPORT 下（由 WifiDeviceManager 一起编排）。本仓库不搬 softAP 扫描，
 * CoAP 扫描链路改由 IOTC_COAP_SUPPORT 门控——那是本仓库唯一定义的特性宏。 */
#if defined(IOTC_WIFI_SUPPORT) || defined(IOTC_COAP_SUPPORT)
#include "wifi_device_manager.h"
#endif
#include "iotc_log.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

class ScanAdapter : public DeviceScanCallback {
public:
    ScanAdapter(std::shared_ptr<DeviceScanCallback> userCb, uint32_t* scanCnt, DeviceAddImpl* owner)
        : userCb_(userCb), scanCnt_(scanCnt), owner_(owner) {}

    void OnDeviceDiscovered(const std::vector<DeviceInfo>& scanResult) override
    {
        userCb_->OnDeviceDiscovered(scanResult);
    }

    void OnDeviceDiscoveryFinished() override
    {
        if (scanCnt_ == nullptr) {
            return;
        }
        --(*scanCnt_);
        if (*scanCnt_ == 0U) {
            // StopDeviceScan() releases this adapter. Keep everything needed after that in local copies.
            const std::shared_ptr<DeviceScanCallback> userCb = userCb_;
            DeviceAddImpl* owner = owner_;
            if (owner != nullptr) {
                owner->StopDeviceScan();
            }
            if (userCb != nullptr) {
                userCb->OnDeviceDiscoveryFinished();
            }
        }
    }

    void OnFailure(int32_t errorCode, const std::string& msg) override
    {
        // StopDeviceScan() releases this adapter. Keep the user callback alive before stopping.
        const std::shared_ptr<DeviceScanCallback> userCb = userCb_;
        DeviceAddImpl* owner = owner_;
        if (owner != nullptr) {
            owner->StopDeviceScan();
        }
        if (userCb != nullptr) {
            userCb->OnFailure(errorCode, msg);
        }
    }

private:
    std::shared_ptr<DeviceScanCallback> userCb_;
    uint32_t* const scanCnt_;
    DeviceAddImpl* const owner_;
};

void DeviceAddImpl::StartDeviceScan(const DeviceScanEntity& entity, std::shared_ptr<DeviceScanCallback> callback)
{
    IOTC_LOGI("StartDeviceScan scanType=%{public}u, scanCount=%{public}u, scanTime=%{public}u, scanInterval=%{public}u",
        entity.mScanType, entity.mScanCount, entity.mScanTime, entity.mScanInterval);
    
    if (!callback) {
        IOTC_LOGE("StartDeviceScan callback is nullptr");
        return;
    }
    totalScan_ = 0U;
    scanAdapter_ = std::make_shared<ScanAdapter>(callback, &totalScan_, this);

#ifdef IOTC_WIFI_SUPPORT
    if (IsValidWifiScanParam(entity)) {
        totalScan_++;
        IOTC_LOGI("StartDeviceScan wifi scan totalScan=%{public}u", totalScan_);
        WifiDeviceManager::GetInstance().ScanWifiDevice(entity, scanAdapter_);
    }
#endif

#if defined(IOTC_WIFI_SUPPORT) || defined(IOTC_COAP_SUPPORT)
    if (IsValidCoapScanParam(entity)) {
        totalScan_++;
        IOTC_LOGI("StartDeviceScan coap scan totalScan=%{public}u", totalScan_);
        WifiDeviceManager::GetInstance().ScanCoapDevice(entity, scanAdapter_);
    }
#endif

#ifdef IOTC_BLE_SUPPORT
    if (IsValidBleScanParam(entity)) {
        totalScan_++;
        IOTC_LOGI("StartDeviceScan ble scan totalScan=%{public}u", totalScan_);
        // BLE 扫描链路内部保存弱引用，这里保留 shared_ptr 语义。
        AddBleDeviceManager::GetInstance().ScanDevice(entity.mScanTime, scanAdapter_);
    }
#endif
    if (totalScan_ == 0U) {
        IOTC_LOGW("StartDeviceScan no enabled scan chain matched");
        ResetScanAdapter();
        callback->OnFailure(CommonConstants::COMMON_NOT_SUPPORT, "requested scan type not supported");
    }
}

void DeviceAddImpl::StopDeviceScan()
{
    IOTC_LOGI("DeviceAddImpl::StopDeviceScan");
#if defined(IOTC_WIFI_SUPPORT) || defined(IOTC_COAP_SUPPORT)
    WifiDeviceManager::GetInstance().StopScan();
#endif
#ifdef IOTC_BLE_SUPPORT
    AddBleDeviceManager::GetInstance().StopScan();
#endif
    scanAdapter_.reset();
    totalScan_ = 0U;
}

void DeviceAddImpl::ResetScanAdapter()
{
    scanAdapter_.reset();
}

#ifdef IOTC_WIFI_SUPPORT
bool DeviceAddImpl::IsValidWifiScanParam(const DeviceScanEntity& entity)
{
    if ((entity.mScanType & ScanAttribute::SCAN_WIFI) == 0) {
        return false;
    }
    if (entity.mScanCount < AddDeviceConstants::MIN_SCAN_COUNT ||
        entity.mScanCount > AddDeviceConstants::MAX_SCAN_COUNT) {
        IOTC_LOGI("IsValidWifiScanParam false: scanCount=%{public}u", entity.mScanCount);
        return false;
    }
    if (entity.mScanInterval < AddDeviceConstants::MIN_SCAN_INTERVAL ||
        entity.mScanInterval > AddDeviceConstants::MAX_SCAN_INTERVAL) {
        IOTC_LOGI("IsValidWifiScanParam false: scanInterval=%{public}u", entity.mScanInterval);
        return false;
    }
    return true;
}
#endif

/* 移植适配：CoAP 扫描参数校验的门控随扫描链路一并从 IOTC_WIFI_SUPPORT
 * 挪到 IOTC_COAP_SUPPORT（见文件头注释）。 */
#if defined(IOTC_WIFI_SUPPORT) || defined(IOTC_COAP_SUPPORT)
bool DeviceAddImpl::IsValidCoapScanParam(const DeviceScanEntity& entity)
{
    if ((entity.mScanType & ScanAttribute::SCAN_COAP) == 0) {
        return false;
    }
    if (entity.mScanCount < AddDeviceConstants::MIN_SCAN_COUNT ||
        entity.mScanCount > AddDeviceConstants::MAX_SCAN_COUNT) {
        IOTC_LOGI("IsValidCoapScanParam false: scanCount=%{public}u", entity.mScanCount);
        return false;
    }
    if (entity.mScanInterval < AddDeviceConstants::MIN_SCAN_INTERVAL ||
        entity.mScanInterval > AddDeviceConstants::MAX_SCAN_INTERVAL) {
        IOTC_LOGI("IsValidCoapScanParam false: scanInterval=%{public}u", entity.mScanInterval);
        return false;
    }
    return true;
}
#endif

#ifdef IOTC_BLE_SUPPORT
bool DeviceAddImpl::IsValidBleScanParam(const DeviceScanEntity& entity)
{
    if ((entity.mScanType & ScanAttribute::SCAN_BLUETOOTH) == 0) {
        return false;
    }
    if (entity.mScanTime < AddDeviceConstants::MIN_SCAN_TIME ||
        entity.mScanTime > AddDeviceConstants::MAX_SCAN_TIME) {
        IOTC_LOGI("IsValidBleScanParam false: scanTime=%{public}u", entity.mScanTime);
        return false;
    }
    return true;
}
#endif

DeviceAddImpl& DeviceAddImpl::GetInstance()
{
    static DeviceAddImpl instance;
    return instance;
}

} // namespace IotcManagement
} // namespace OHOS
