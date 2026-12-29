/*
 * Copyright (c) 2024-2024 Huawei Device Co., Ltd.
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

#ifndef IOTC_MANAGEMENT_DEVICE_H
#define IOTC_MANAGEMENT_DEVICE_H

#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include "iotc_management_def.h"

namespace OHOS {
namespace IotcManagement {

struct LocalControlDeviceInfo {
    std::string devId;
    std::string authCodeId;
    std::string sessId;
    uint32_t protocol;
    std::string bridgeVersion;
};

struct AddDeviceInfo {
    std::string baseUrl;
    std::string mac;
    std::string ssid;
    std::string deviceId;
    LocalControlDeviceInfo localControlDeviceInfo {};
};

struct DeviceInfo : AddDeviceInfo {
    std::string prodId;
    std::string subProdId;
    std::string udid;
    std::string deviceModel;
    ScanProtocol scannedProtocol;
    uint32_t protocolVersion;
    int32_t rssi;
    std::string deviceSn;
    bool isSupportCertificateAuthenticate;
    bool isSupportPSKAuthenticate;
    bool isSupportNFCPINAuthenticate;
    bool isSupportQRCodeAuthenticate;
    bool isSupportSoftApAuthenticate;
    bool isSupportBLEAuthenticate;

    DeviceInfo()
        : scannedProtocol(ScanProtocol::ALL),
          protocolVersion(1),
          rssi(-1),
          isSupportCertificateAuthenticate(false),
          isSupportPSKAuthenticate(false),
          isSupportNFCPINAuthenticate(false),
          isSupportQRCodeAuthenticate(false),
          isSupportSoftApAuthenticate(false),
          isSupportBLEAuthenticate(false) {}
};
} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_MANAGEMENT_DEVICE_H