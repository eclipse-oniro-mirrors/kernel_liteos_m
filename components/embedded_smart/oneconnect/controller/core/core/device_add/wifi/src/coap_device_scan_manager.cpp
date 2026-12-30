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

#include "coap_device_scan_manager.h"
#include "coap_oh_device_info_builder.h"
#include "coap_oh_local_control_device_info_builder.h"
#include "crypto_sha256.h"
#include "iotc_constants.h"
#include "iotc_json_object.h"
#include "iotc_log.h"
#include "local_coap_client.h"
/* 移植适配（见 docs/porting-notes.md）：上游经 wifi_utils.h（wifi_lite C API）判断
 * 是否连着 WLAN；改为本组件的网卡提供方，以太网与 Wi-Fi 统一处理。 */
#include "iot_net_utils.h"

namespace OHOS {
namespace IotcManagement {
namespace {
constexpr size_t MIN_SN_SUFFIX_LENGTH = 4;
const std::string COAP_SSID_AUTHENTICATED_PREFIX = "OH-";
const std::string COAP_SSID_UNAUTHENTICATED_PREFIX = "Oh-";
const std::string COAP_SSID_SUFFIX = "a";
const std::string COAP_SSID_DEFAULT_DEVICE_ID = "coapdevice";

std::string BuildSnSuffix(std::string sn) {
  if (sn.length() > MIN_SN_SUFFIX_LENGTH) {
    sn = sn.substr(sn.length() - MIN_SN_SUFFIX_LENGTH);
  }
  if (sn.length() < MIN_SN_SUFFIX_LENGTH) {
    sn = std::string(MIN_SN_SUFFIX_LENGTH - sn.length(), '0') + sn;
  }
  return sn;
}

std::string BuildCoapUdid(const DeviceInfo &deviceInfo, std::string &source) {
  if (!deviceInfo.mac.empty() && !deviceInfo.deviceSn.empty()) {
    source = "mac-sn";
    return CryptoSha256::CalcSha256HexString(
        deviceInfo.mac + BuildSnSuffix(deviceInfo.deviceSn));
  }
  if (!deviceInfo.mac.empty()) {
    source = "mac";
    return CryptoSha256::CalcSha256HexString("coap:mac:" + deviceInfo.mac);
  }
  if (!deviceInfo.prodId.empty() && !deviceInfo.deviceSn.empty()) {
    source = "prod-sn";
    return CryptoSha256::CalcSha256HexString(
        "coap:prod-sn:" + deviceInfo.prodId + "|" + deviceInfo.deviceSn);
  }
  if (!deviceInfo.deviceId.empty()) {
    source = "devId";
    return CryptoSha256::CalcSha256HexString("coap:devId:" + deviceInfo.deviceId);
  }
  if (!deviceInfo.localControlDeviceInfo.authCodeId.empty()) {
    source = "authCodeId";
    return CryptoSha256::CalcSha256HexString(
        "coap:authCodeId:" + deviceInfo.localControlDeviceInfo.authCodeId);
  }
  if (!deviceInfo.baseUrl.empty()) {
    source = "baseUrl-temporary";
    return CryptoSha256::CalcSha256HexString("coap:baseUrl:" + deviceInfo.baseUrl);
  }
  source = "none";
  return "";
}

std::string BuildCoapSsid(const std::string &deviceId, uint32_t version,
                          const std::string &productId, const std::string &sn,
                          bool hasAuthCodeId) {
  if (productId.empty() || sn.empty()) {
    return "";
  }
  const std::string &ssidDeviceId = deviceId.empty() ? COAP_SSID_DEFAULT_DEVICE_ID : deviceId;
  const std::string &prefix = hasAuthCodeId
                                  ? COAP_SSID_AUTHENTICATED_PREFIX
                                  : COAP_SSID_UNAUTHENTICATED_PREFIX;
  return prefix + ssidDeviceId + "-" + std::to_string(version) + productId + sn +
         COAP_SSID_SUFFIX;
}

std::string GetStringOrNumber(IotcJsonObject *jsonObj,
                              const std::string &name) {
  if (jsonObj == nullptr || !jsonObj->HasObject(name)) {
    return "";
  }
  std::string value = jsonObj->GetString(name);
  if (!value.empty()) {
    return value;
  }
  int32_t number = jsonObj->GetNumber(name, -1);
  return number >= 0 ? std::to_string(number) : "";
}

uint32_t GetProtocol(IotcJsonObject *jsonObj) {
  if (jsonObj == nullptr) {
    return 0;
  }
  int32_t protocol = jsonObj->GetNumber(CommonConstants::PROTOCOL, -1);
  if (protocol < 0) {
    protocol = jsonObj->GetNumber(CommonConstants::PROTOCOL_LEGACY, -1);
  }
  return protocol >= 0 ? static_cast<uint32_t>(protocol) : 0;
}

bool HasParsedDeviceInfo(const DeviceInfo &deviceInfo) {
  return !deviceInfo.udid.empty() || !deviceInfo.prodId.empty() ||
         !deviceInfo.deviceId.empty();
}
} // namespace

CoapDeviceScanManager::CoapDeviceScanManager() {}

CoapDeviceScanManager::~CoapDeviceScanManager() {}

void CoapDeviceScanManager::StartScanCoapDevice(
    uint32_t scanType, std::shared_ptr<DeviceScanCallback> callback) {
  IOTC_LOGI("StartScanCoapDevice");
  if (!callback) {
    IOTC_LOGE("StartScanCoapDevice callback is null");
    return;
  }
  auto scanCallback = std::make_shared<OneDeviceScanCallbackImpl>();
  scanCallback->onDeviceDiscovered = [callback](const DeviceInfo &scanResult) {
    /* 移植新增：发现应答的设备信息落入协议日志，
     * 联调时能直接看到发现了谁。 */
    IOTC_LOGI("onDeviceDiscovered udid=%{public}s prodId=%{public}s sn=%{public}s baseUrl=%{public}s",
              scanResult.udid.c_str(), scanResult.prodId.c_str(),
              scanResult.deviceSn.c_str(), scanResult.baseUrl.c_str());
    std::vector<DeviceInfo> devList;
    devList.push_back(scanResult);
    callback->OnDeviceDiscovered(devList);
  };

  Scan(scanType, scanCallback);
}

void CoapDeviceScanManager::Scan(
    uint32_t coapScanType, std::shared_ptr<OneDeviceScanCallback> callback) {
  /* 移植适配：原为 WifiUtils::GetInstance().HasConnectedToWLAN()（wifi_lite，
   * 见文件头注释）；有可用本机 IP 即视为已接入网络，等价于上游的联网前提。 */
  const std::string localIp = IotNetUtils::GetLocalIp();
  if (localIp.empty()) {
    IOTC_LOGE("Scan local ip is unavailable");
    return;
  }
  const uint32_t maskCloudSetup =
      static_cast<uint32_t>(CoapScanType::OH_CLOUDSETUP_5683);
  const uint32_t maskLocalCtrl =
      static_cast<uint32_t>(CoapScanType::OH_LOCALCTROL_5686);
  if (coapScanType & maskCloudSetup) {
    // oh
    ScanOhCoapDevice(callback);
  }
  if (coapScanType & maskLocalCtrl) {
    // oh
    ScanOhLocalControlCoapDevice(callback);
  }
}

void CoapDeviceScanManager::ScanOhCoapDevice(
    std::shared_ptr<OneDeviceScanCallback> callback) {
  IOTC_LOGI("ScanOhCoapDevice: start scan OH coap device");

  if (!callback) {
    IOTC_LOGE("ScanOhCoapDevice callback is null");
    return;
  }

  auto builder = std::make_shared<CoapOhDeviceInfoBuilder>();
  auto localCoapClient = std::make_shared<LocalCoapClient>();
  if (!builder || !localCoapClient) {
    IOTC_LOGE("create CoapOhDeviceInfoBuilder or LocalCoapClient failed");
    return;
  }

  /* 移植新增：发现请求的目标落入协议日志（组播地址
   * 与官方发现查询），联调时能直接看到往哪发了什么。 */
  IOTC_LOGI("ScanOhCoapDevice: discovery request GET coap://%{public}s:%{public}d%{public}s",
            builder->GetServer().c_str(), builder->GetPort(), builder->GetUri().c_str());

  std::weak_ptr<CoapDeviceScanManager> weakSelf(shared_from_this());
  auto scanCallback = [callback,
                       weakSelf](std::shared_ptr<BaseEntityModel> entity) {
    if (!entity) {
      IOTC_LOGW("ScanOhCoapDevice response entity is null");
      return;
    }

    auto self = weakSelf.lock();
    if (!self) {
      IOTC_LOGW("CoapDeviceScanManager already destroyed, drop device report");
      return;
    }

    DeviceInfo deviceInfo;
    self->ParseToIotDeviceInfo(entity, deviceInfo);
    if (HasParsedDeviceInfo(deviceInfo)) {
      callback->OnDeviceDiscovered(deviceInfo);
    }
  };

  localCoapClient->Discover(builder, scanCallback);
}

void CoapDeviceScanManager::ScanOhLocalControlCoapDevice(
    std::shared_ptr<OneDeviceScanCallback> callback) {
  IOTC_LOGI("ScanOhLocalControlCoapDevice: start scan OH coap device");

  if (!callback) {
    IOTC_LOGE("ScanOhLocalControlCoapDevice callback is null");
    return;
  }

  auto builder = std::make_shared<CoapOhLocalControlDeviceInfoBuilder>();
  auto localCoapClient = std::make_shared<LocalCoapClient>();
  if (!builder || !localCoapClient) {
    IOTC_LOGE(
        "create CoapOhLocalControlDeviceInfoBuilder or LocalCoapClient failed");
    return;
  }

  /* 移植新增：同 ScanOhCoapDevice 的请求目标日志。 */
  IOTC_LOGI(
      "ScanOhLocalControlCoapDevice: discovery request GET coap://%{public}s:%{public}d%{public}s",
      builder->GetServer().c_str(), builder->GetPort(), builder->GetUri().c_str());

  std::weak_ptr<CoapDeviceScanManager> weakSelf(shared_from_this());
  auto scanCallback = [callback,
                       weakSelf](std::shared_ptr<BaseEntityModel> entity) {
    if (!entity) {
      IOTC_LOGW("ScanOhLocalControlCoapDevice response entity is null");
      return;
    }

    auto self = weakSelf.lock();
    if (!self) {
      IOTC_LOGW("CoapDeviceScanManager already destroyed, drop device report");
      return;
    }

    DeviceInfo deviceInfo;
    self->ParseToIotDeviceInfo(entity, deviceInfo);
    if (HasParsedDeviceInfo(deviceInfo)) {
      callback->OnDeviceDiscovered(deviceInfo);
    }
  };

  localCoapClient->Discover(builder, scanCallback);
}

void CoapDeviceScanManager::ParseToIotDeviceInfo(
    std::shared_ptr<BaseEntityModel> response, DeviceInfo &deviceInfo) {
  if (!response) {
    IOTC_LOGE("ParseToIotDeviceInfo response is null");
    return;
  }
  if (response->errorCode != CommonConstants::COMMON_SUCCESS ||
      response->responseData.empty()) {
    IOTC_LOGE("ParseToIotDeviceInfo response invalid, errorCode=%{public}d",
              response->errorCode);
    return;
  }
  auto josnObj = IotcJsonObject::Parse(response->responseData);
  if (josnObj == nullptr) {
    IOTC_LOGE("ParseToIotDeviceInfo Parse josn error");
    return;
  }
  if (josnObj->GetJsonObject() == nullptr) {
    IOTC_LOGE("ParseToIotDeviceInfo Parse josn error");
    delete josnObj;
    return;
  }
  deviceInfo.scannedProtocol = ScanProtocol::COAP;
  deviceInfo.protocolVersion = 1;
  deviceInfo.baseUrl = josnObj->GetString(CommonConstants::BASE_URL);
  deviceInfo.deviceId = josnObj->GetString(CommonConstants::DEV_ID);
  deviceInfo.localControlDeviceInfo.devId = deviceInfo.deviceId;
  deviceInfo.localControlDeviceInfo.authCodeId =
      josnObj->GetString(CommonConstants::AUTH_CODE_ID);
  deviceInfo.localControlDeviceInfo.sessId = josnObj->GetString(CommonConstants::SESS_ID);
  deviceInfo.localControlDeviceInfo.protocol = GetProtocol(josnObj);
  deviceInfo.localControlDeviceInfo.bridgeVersion =
      GetStringOrNumber(josnObj, CommonConstants::BRIDGE_VERSION);

  auto devInfo = josnObj->GetObj(CommonConstants::DEV_INFO);
  if (devInfo == nullptr || devInfo->GetJsonObject() == nullptr) {
    std::string udidSource;
    deviceInfo.udid = BuildCoapUdid(deviceInfo, udidSource);

    josnObj->DeleteJson();
    delete josnObj;
    if(devInfo != nullptr){
      delete devInfo;
    }
    return;
  }
  std::string mac = devInfo->GetString(CommonConstants::MAC);
  std::string sn = devInfo->GetString(CommonConstants::SN);
  deviceInfo.prodId = devInfo->GetString(CommonConstants::PROD_ID);
  deviceInfo.subProdId = devInfo->GetString(CommonConstants::SUB_PROD_ID);
  deviceInfo.deviceModel = devInfo->GetString(CommonConstants::MODEL);
  deviceInfo.deviceSn = sn;
  deviceInfo.mac = mac;
  if (deviceInfo.deviceId.empty()) {
    deviceInfo.deviceId = devInfo->GetString(CommonConstants::DEV_ID);
    deviceInfo.localControlDeviceInfo.devId = deviceInfo.deviceId;
  }
  deviceInfo.ssid = BuildCoapSsid(
      deviceInfo.deviceId, deviceInfo.protocolVersion, deviceInfo.prodId, sn,
      !deviceInfo.localControlDeviceInfo.authCodeId.empty());
  std::string udidSource;
  deviceInfo.udid = BuildCoapUdid(deviceInfo, udidSource);
  josnObj->DeleteJson();
  delete josnObj;
  delete devInfo;
}

void CoapDeviceScanManager::StopScan() { IOTC_LOGI("StopScan coap"); }
} // namespace IotcManagement
} // namespace OHOS
