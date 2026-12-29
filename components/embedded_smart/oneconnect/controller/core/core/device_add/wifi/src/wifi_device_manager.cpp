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
 * 移植适配（见 docs/porting-notes.md）：与头文件同因——去掉 softAP 扫描
 * （ScanWifiDevice/StartNextWifiScan/OnWifiScanCompleted 与 addSoftApScanManager_、
 * iot_wifi_manager.h 依赖），保留 CoAP 扫描编排。ScanCoapDevice、
 * ClearCoapIntervalId 与上游逐行一致；StopScan 除了停用 softAP 扫描器，
 * 还少了复位 Wi-Fi 扫描状态的一段（wifiMutex_/wifiScanCount_ 等随成员一并
 * 删除）。
 */

#include "wifi_device_manager.h"
#include "iotc_log.h"
#include "interval_timer.h"

namespace OHOS {
namespace IotcManagement {

WifiDeviceManager::WifiDeviceManager()
    : coapScanCount_(0),
      coapIntervalId_(INVALID_TIMER_ID),
      isCoapScanning_(false),
      coapDeviceScanManager_(std::make_shared<CoapDeviceScanManager>())
{
}

WifiDeviceManager& WifiDeviceManager::GetInstance()
{
    static WifiDeviceManager instance;
    return instance;
}

WifiDeviceManager::~WifiDeviceManager()
{
    StopScan();
}

void WifiDeviceManager::ScanCoapDevice(const DeviceScanEntity& entity, std::shared_ptr<DeviceScanCallback> callback)
{
    IOTC_LOGI("ScanCoapDevice scanType=%{public}d, scanCount=%{public}d, scanInterval=%{public}d",
        entity.mScanType, entity.mScanCount, entity.mScanInterval);
    if (!callback) {
        IOTC_LOGE("ScanCoapDevice callback is null");
        return;
    }
    if ((entity.mScanType & ScanAttribute::SCAN_COAP) == 0) {
        IOTC_LOGW("WifiDeviceManager ScanAttribute not SCAN_COAP");
        return;
    }
    std::lock_guard<std::mutex> lock(coapMutex_);
    if (isCoapScanning_) {
        IOTC_LOGI("Coap scan already in progress");
        return;
    }
    isCoapScanning_ = true;
    ClearCoapIntervalId();
    coapScanCount_ = entity.mScanCount;

    auto scanFunc = [this, callback]() {
        int32_t currCount = 0;
        {
            std::lock_guard<std::mutex> lock(coapMutex_);
            currCount = coapScanCount_;
        }
        if (currCount <= 0) {
            IOTC_LOGI("CoapScanTimerThread finish, remaining scan count=%{public}d", currCount);
            {
                std::lock_guard<std::mutex> lock(coapMutex_);
                isCoapScanning_ = false;
                ClearCoapIntervalId();
            }
            callback->OnDeviceDiscoveryFinished();
            return;
        }
        {
            std::lock_guard<std::mutex> lock(coapMutex_);
            coapScanCount_--;
            currCount = coapScanCount_;
        }
        IOTC_LOGI("CoapScanTimerThread retry, remaining scan count=%{public}d", currCount);
        uint32_t coapScanType = (static_cast<uint32_t>(CoapScanType::CLOUDSETUP_5683) |
            static_cast<uint32_t>(CoapScanType::SUB_BROADCAST_5683) |
            static_cast<uint32_t>(CoapScanType::BROADCAST_5683) |
            static_cast<uint32_t>(CoapScanType::OH_CLOUDSETUP_5683) |
            static_cast<uint32_t>(CoapScanType::OH_LOCALCTROL_5686));
        coapDeviceScanManager_->StartScanCoapDevice(coapScanType, callback);
    };

    SetTimeoutTimer(0, scanFunc);
    IntervalId id = SetIntervalTimer(entity.mScanInterval, scanFunc);
    if (id != -1) {
        coapIntervalId_ = id;
    } else {
        IOTC_LOGE("Create coap scan interval timer failed");
        // 定时器创建失败，重置扫描状态
        std::lock_guard<std::mutex> lock(coapMutex_);
        isCoapScanning_ = false;
    }
}

void WifiDeviceManager::ClearCoapIntervalId()
{
    if (coapIntervalId_ != INVALID_TIMER_ID) {
        ClearIntervalTimer(coapIntervalId_);
        coapIntervalId_ = INVALID_TIMER_ID;
    }
}

void WifiDeviceManager::StopScan()
{
    IOTC_LOGI("WifiDeviceManager StopScan");

    {
        std::lock_guard<std::mutex> lock(coapMutex_);
        ClearCoapIntervalId();
        isCoapScanning_ = false;
        coapScanCount_ = 0;
    }

    coapDeviceScanManager_->StopScan();
}

} // namespace IotcManagement
} // namespace OHOS
