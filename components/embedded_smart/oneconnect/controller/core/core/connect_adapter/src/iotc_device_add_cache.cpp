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

#include "iotc_device_add_cache.h"
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {
namespace {
constexpr const char *COAP_SSID_AUTHENTICATED_PREFIX = "OH-";
constexpr const char *COAP_SSID_UNAUTHENTICATED_PREFIX = "Oh-";
constexpr const char *COAP_SSID_SUFFIX = "a";

bool IsSameLogicalDevice(const DeviceInfo& left, const DeviceInfo& right)
{
    return !left.prodId.empty() && !left.deviceSn.empty() &&
        left.prodId == right.prodId && left.deviceSn == right.deviceSn;
}

std::string GetCoapDeviceId(const DeviceInfo& deviceInfo)
{
    if (!deviceInfo.localControlDeviceInfo.devId.empty()) {
        return deviceInfo.localControlDeviceInfo.devId;
    }
    return deviceInfo.deviceId;
}

void UpdateCoapSsid(DeviceInfo& deviceInfo)
{
    const std::string deviceId = GetCoapDeviceId(deviceInfo);
    if (deviceId.empty() || deviceInfo.prodId.empty() || deviceInfo.deviceSn.empty()) {
        return;
    }
    const char *prefix = deviceInfo.localControlDeviceInfo.authCodeId.empty()
        ? COAP_SSID_UNAUTHENTICATED_PREFIX : COAP_SSID_AUTHENTICATED_PREFIX;
    deviceInfo.ssid = std::string(prefix) + deviceId + "-" + std::to_string(deviceInfo.protocolVersion) +
        deviceInfo.prodId + deviceInfo.deviceSn + COAP_SSID_SUFFIX;
}

bool IsSameCoapDevice(const DeviceInfo& left, const DeviceInfo& right)
{
    if (left.scannedProtocol != ScanProtocol::COAP || right.scannedProtocol != ScanProtocol::COAP) {
        return false;
    }
    const std::string leftId = GetCoapDeviceId(left);
    const std::string rightId = GetCoapDeviceId(right);
    return !leftId.empty() && leftId == rightId;
}

bool HasPhysicalCoapIdentity(const DeviceInfo& deviceInfo)
{
    return !deviceInfo.mac.empty() && !deviceInfo.deviceSn.empty() &&
        deviceInfo.udid != GetCoapDeviceId(deviceInfo);
}

void MergeCoapLocalControlInfo(DeviceInfo& target, const DeviceInfo& source)
{
    if (!source.baseUrl.empty()) {
        target.baseUrl = source.baseUrl;
    }
    if (!source.deviceId.empty()) {
        target.deviceId = source.deviceId;
    }
    if (!source.localControlDeviceInfo.devId.empty()) {
        target.localControlDeviceInfo.devId = source.localControlDeviceInfo.devId;
    }
    if (!source.localControlDeviceInfo.authCodeId.empty()) {
        target.localControlDeviceInfo.authCodeId = source.localControlDeviceInfo.authCodeId;
        target.localControlDeviceInfo.sessId = source.localControlDeviceInfo.sessId;
    } else if (!source.localControlDeviceInfo.sessId.empty()) {
        target.localControlDeviceInfo.sessId = source.localControlDeviceInfo.sessId;
    }
    if (source.localControlDeviceInfo.protocol != 0) {
        target.localControlDeviceInfo.protocol = source.localControlDeviceInfo.protocol;
    }
    if (!source.localControlDeviceInfo.bridgeVersion.empty()) {
        target.localControlDeviceInfo.bridgeVersion = source.localControlDeviceInfo.bridgeVersion;
    }
    UpdateCoapSsid(target);
}

bool IsOhBleCandidate(const DeviceInfo& deviceInfo)
{
    return deviceInfo.protocolVersion == 1 ||
        deviceInfo.ssid.rfind("Oh-", 0) == 0;
}

bool IsBetterCandidate(const DeviceInfo& candidate, const DeviceInfo& cachedDevice)
{
    if (!IsSameLogicalDevice(candidate, cachedDevice)) {
        return false;
    }
    return IsOhBleCandidate(candidate) && !IsOhBleCandidate(cachedDevice);
}
}

IotDeviceAddCache& IotDeviceAddCache::GetInstance()
{
    static IotDeviceAddCache instance;
    return instance;
}

bool IotDeviceAddCache::GetIotDeviceInfoFromCache(const std::string& udid, DeviceInfo& deviceInfo)
{
    IOTC_LOGI("getIotDeviceInfoFromCache, udid = %{public}s", udid.c_str());
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = deviceInfoMap_.find(udid);
    if (it == deviceInfoMap_.end()) {
        return false;
    }
    deviceInfo = it->second;
    return true;
}

void IotDeviceAddCache::SetIotDeviceInfoToCache(const std::string& udid, const DeviceInfo& deviceInfo)
{
    IOTC_LOGI("setIotDeviceInfoToCache, udid = %{public}s", udid.c_str());
    std::lock_guard<std::mutex> lock(mutex_);
    deviceInfoMap_[udid] = deviceInfo;
}

void IotDeviceAddCache::LoadToCache(const std::vector<DeviceInfo>& scanResultList)
{
    std::lock_guard<std::mutex> lock(mutex_);
    for (size_t i = 0; i < scanResultList.size(); ++i) {
        const DeviceInfo& deviceInfo = scanResultList[i];
        if (deviceInfo.udid.empty()) {
            continue;
        }
        deviceInfoMap_[deviceInfo.udid] = deviceInfo;
    }
}

bool IotDeviceAddCache::IsDeviceInfoInCache(const DeviceInfo& deviceInfo) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (!deviceInfo.udid.empty() && deviceInfoMap_.find(deviceInfo.udid) != deviceInfoMap_.end()) {
        return true;
    }

    for (const auto& item : deviceInfoMap_) {
        const DeviceInfo& cachedDevice = item.second;
        if (!deviceInfo.mac.empty() && deviceInfo.mac == cachedDevice.mac) {
            return true;
        }
        if (IsSameCoapDevice(deviceInfo, cachedDevice)) {
            return true;
        }
        if (!deviceInfo.prodId.empty() && !deviceInfo.deviceSn.empty() &&
            deviceInfo.prodId == cachedDevice.prodId && deviceInfo.deviceSn == cachedDevice.deviceSn) {
            return true;
        }
    }
    return false;
}

bool IotDeviceAddCache::UpdateIfBetterCandidate(const DeviceInfo& deviceInfo)
{
    if (deviceInfo.udid.empty()) {
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    for (auto it = deviceInfoMap_.begin(); it != deviceInfoMap_.end(); ++it) {
        if (IsSameCoapDevice(deviceInfo, it->second)) {
            IOTC_LOGI("merge CoAP scan result cachedUdid=%{public}s incomingUdid=%{public}s "
                "devId=%{public}s authCodeIdEmpty=%{public}d",
                it->first.c_str(), deviceInfo.udid.c_str(), GetCoapDeviceId(deviceInfo).c_str(),
                deviceInfo.localControlDeviceInfo.authCodeId.empty());
            if (!HasPhysicalCoapIdentity(it->second) && HasPhysicalCoapIdentity(deviceInfo)) {
                DeviceInfo merged = deviceInfo;
                MergeCoapLocalControlInfo(merged, it->second);
                IOTC_LOGI("promote CoAP cache key to physical UDID oldUdid=%{public}s newUdid=%{public}s",
                    it->first.c_str(), deviceInfo.udid.c_str());
                deviceInfoMap_.erase(it);
                deviceInfoMap_[deviceInfo.udid] = merged;
                return true;
            }
            MergeCoapLocalControlInfo(it->second, deviceInfo);
            deviceInfoMap_[deviceInfo.udid] = it->second;
            return true;
        }
        const bool samePhysicalDevice =
            (!deviceInfo.mac.empty() && deviceInfo.mac == it->second.mac) ||
            IsSameLogicalDevice(deviceInfo, it->second);
        if (deviceInfo.scannedProtocol == ScanProtocol::COAP && samePhysicalDevice) {
            deviceInfoMap_[deviceInfo.udid] = deviceInfo;
            return true;
        }
        if (!IsBetterCandidate(deviceInfo, it->second)) {
            continue;
        }
        IOTC_LOGI("update better scan candidate oldUdid=%{public}s oldMac=%{public}s oldSsid=%{public}s "
            "newUdid=%{public}s newMac=%{public}s newSsid=%{public}s",
            it->first.c_str(), it->second.mac.c_str(), it->second.ssid.c_str(),
            deviceInfo.udid.c_str(), deviceInfo.mac.c_str(), deviceInfo.ssid.c_str());
        deviceInfoMap_.erase(it);
        deviceInfoMap_[deviceInfo.udid] = deviceInfo;
        return true;
    }
    return false;
}

void IotDeviceAddCache::ClearCache()
{
    std::lock_guard<std::mutex> lock(mutex_);
    deviceInfoMap_.clear();
}

} // namespace IotcManagement
} // namespace OHOS
