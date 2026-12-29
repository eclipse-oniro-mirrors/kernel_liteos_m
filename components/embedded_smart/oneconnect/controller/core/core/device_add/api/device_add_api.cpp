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

#include "device_add_api.h"
#include "device_add_impl.h"
#include "iotc_log.h"
#include "device_scan_entity.h"

namespace OHOS {
namespace IotcManagement {

void DeviceAddApi::ScanDevice(const DeviceScanEntity& entity, std::shared_ptr<DeviceScanCallback> callback)
{
    IOTC_LOGI("DeviceAddApi::ScanDevice scanType=%{public}u", entity.mScanType);
    DeviceAddImpl::GetInstance().StartDeviceScan(entity, callback);
}

void DeviceAddApi::StopScan()
{
    IOTC_LOGI("DeviceAddApi::StopScan");
    DeviceAddImpl::GetInstance().StopDeviceScan();
}

} // namespace IotcManagement
} // namespace OHOS
