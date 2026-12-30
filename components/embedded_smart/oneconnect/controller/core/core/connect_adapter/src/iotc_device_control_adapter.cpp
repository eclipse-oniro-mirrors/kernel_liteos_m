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

#include "iotc_device_control_adapter.h"
#include "device_manager_impl.h"
#include "iotc_log.h"
#include "iotc_json_object.h"
#include "iotc_constants.h"
#include <memory>
#include <string>

namespace OHOS {
namespace IotcManagement {
namespace {
bool IsValidSubscribeType(uint32_t subscribeType)
{
    return subscribeType == CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT ||
        subscribeType == CommonConstants::SUBSCRIBE_TYPE_STATE_REPORT;
}
} // namespace

IotDeviceControlAdapter& IotDeviceControlAdapter::GetInstance()
{
    static IotDeviceControlAdapter instance;
    return instance;
}

bool IotDeviceControlAdapter::ValidateUdid(const std::string& udid)
{
    return !udid.empty();
}

bool IotDeviceControlAdapter::GetDeviceInfo(const std::string& udid, DeviceInfo& deviceInfo)
{
    return IotDeviceAddCache::GetInstance().GetIotDeviceInfoFromCache(udid, deviceInfo);
}

bool IotDeviceControlAdapter::ParseJsonToIotCustomInfoParam(const std::string& json, IotCustomInfoParam& params)
{
    IotcJsonObject* jsonObj = IotcJsonObject::Parse(json);
    if (jsonObj == nullptr || jsonObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("ParseJsonToIotCustomInfoParam parse json failed");
        if (jsonObj != nullptr) delete jsonObj;
        return false;
    }

    params.udid = jsonObj->GetString(CommonConstants::UDID);
    params.pinCode = jsonObj->GetString(CommonConstants::PIN_CODE);
    params.connectType = jsonObj->GetNumber(CommonConstants::CONNECT_TYPE, -1);

    IotcJsonObject* authInfoObj = jsonObj->GetObj(CommonConstants::AUTH_INFO);
    if (authInfoObj != nullptr && authInfoObj->GetJsonObject() != nullptr) {
        params.authInfo.authCodeId = authInfoObj->GetString(CommonConstants::AUTH_CODE_ID);
        params.authInfo.authCode = authInfoObj->GetString(CommonConstants::AUTH_CODE);
        params.authInfo.uidHash = authInfoObj->GetString(CommonConstants::UID_HASH);
        params.authInfo.devId = authInfoObj->GetString(CommonConstants::DEV_ID);
        params.authInfo.authType = authInfoObj->GetString(CommonConstants::AUTH_TYPE);
        params.authInfo.authParam = authInfoObj->GetString(CommonConstants::AUTH_PARAM);
        if (authInfoObj != nullptr) delete authInfoObj;
    }
    jsonObj->DeleteJson();
    delete jsonObj;
    return true;
}

#ifdef IOTC_COAP_SUPPORT
bool IotDeviceControlAdapter::ParseJsonToWifiConfigNetParam(const std::string& json, WifiConfigNetParam& params)
{
    IotcJsonObject* jsonObj = IotcJsonObject::Parse(json);
    if (jsonObj == nullptr || jsonObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("ParseJsonToWifiConfigNetParam parse json failed");
        if (jsonObj != nullptr) delete jsonObj;
        return false;
    }

    params.udid = jsonObj->GetString(CommonConstants::UDID);
    params.pinCode = jsonObj->GetString(CommonConstants::PIN_CODE);
    params.connectType = jsonObj->GetNumber(CommonConstants::CONNECT_TYPE, ScanAttribute::SCAN_WIFI);
    if (params.connectType == ScanAttribute::SCAN_WIFI) {
        params.wifiSsid = jsonObj->GetString(CommonConstants::WIFI_SSID);
        params.wifiPwd = jsonObj->GetString(CommonConstants::WIFI_PWD);
    } else if (params.connectType == ScanAttribute::SCAN_COAP) {
        params.wifiSsid.clear();
        params.wifiPwd.clear();
    } else {
        IOTC_LOGE("ParseJsonToWifiConfigNetParam invalid connectType=%{public}d", params.connectType);
        jsonObj->DeleteJson();
        delete jsonObj;
        return false;
    }

    IotcJsonObject* authInfoObj = jsonObj->GetObj(CommonConstants::AUTH_INFO);
    if (authInfoObj != nullptr && authInfoObj->GetJsonObject() != nullptr) {
        params.authInfo.authCodeId = authInfoObj->GetString(CommonConstants::AUTH_CODE_ID);
        params.authInfo.authCode = authInfoObj->GetString(CommonConstants::AUTH_CODE);
        params.authInfo.uidHash = authInfoObj->GetString(CommonConstants::UID_HASH);
        params.authInfo.devId = authInfoObj->GetString(CommonConstants::DEV_ID);
        params.authInfo.authType = authInfoObj->GetString(CommonConstants::AUTH_TYPE);
        params.authInfo.authParam = authInfoObj->GetString(CommonConstants::AUTH_PARAM);
        if (authInfoObj != nullptr) delete authInfoObj;
    }
    jsonObj->DeleteJson();
    delete jsonObj;
    return true;
}

bool IotDeviceControlAdapter::ValidateConfigureNetworkParam(const WifiConfigNetParam& params)
{
    if (!ValidateUdid(params.udid) || params.pinCode.empty()) {
        IOTC_LOGE("ValidateConfigureNetworkParam invalid udid or pinCode");
        return false;
    }
    if (params.connectType == ScanAttribute::SCAN_WIFI && params.wifiSsid.empty()) {
        IOTC_LOGE("ValidateConfigureNetworkParam wifiSsid is empty for SCAN_WIFI");
        return false;
    }
    if (params.authInfo.devId.empty() || params.authInfo.authCodeId.empty() || params.authInfo.authCode.empty()) {
        IOTC_LOGE("ValidateConfigureNetworkParam authInfo is invalid");
        return false;
    }
    return true;
}
#endif

int32_t IotDeviceControlAdapter::StartConnectDevice(const std::string& json, std::shared_ptr<BaseCallback> callback)
{
    IOTC_LOGI("StartConnectDevice json = %{public}s", json.c_str());
    if (!callback) {
        IOTC_LOGE("StartConnectDevice callback is null");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    IotCustomInfoParam params;
    if (!ParseJsonToIotCustomInfoParam(json, params)) {
        IOTC_LOGE("StartConnectDevice parse json failed");
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    int32_t ret;
    if (params.connectType == ScanAttribute::SCAN_BLUETOOTH) {
#ifdef IOTC_BLE_SUPPORT
        ret = StartConnectBleDevice(params, callback);
#else
        callback->OnResult(CommonConstants::COMMON_NOT_SUPPORT, "", "ble not supported");
        ret = CommonConstants::COMMON_NOT_SUPPORT;
#endif
#ifdef IOTC_WIFI_SUPPORT
    } else if (params.connectType == ScanAttribute::SCAN_WIFI) {
        ret = StartConnectWifiDevice(params, callback);
#endif
#ifdef IOTC_COAP_SUPPORT
    } else if (params.connectType == ScanAttribute::SCAN_COAP) {
        ret = StartConnectCoapDevice(params, callback);
#endif
    } else {
        IOTC_LOGE("StartConnectDevice invalid connectType");
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid connectType");
        ret = CommonConstants::COMMON_PARAMETER_INVALID;
    }

    return ret;
}

#ifdef IOTC_COAP_SUPPORT
int32_t IotDeviceControlAdapter::StartConfigureNetwork(const std::string& json, std::shared_ptr<BaseCallback> callback)
{
    IOTC_LOGI("StartConfigureNetwork call");
    if (!callback) {
        IOTC_LOGE("StartConfigureNetwork callback is null");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    WifiConfigNetParam params;
    if (!ParseJsonToWifiConfigNetParam(json, params)) {
        IOTC_LOGE("StartConfigureNetwork parse json failed");
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    if (!ValidateConfigureNetworkParam(params)) {
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid configure network param");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    DeviceInfo deviceInfo;
    if (!GetDeviceInfo(params.udid, deviceInfo)) {
        IOTC_LOGE("StartConfigureNetwork: device info is null");
        callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED, "", "Device Not Connected");
        return CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED;
    }
    if (params.connectType == ScanAttribute::SCAN_WIFI) {
#ifdef IOTC_WIFI_SUPPORT
        DeviceManagerImpl::GetInstance().StartWifiConfigNet(params, deviceInfo, callback);
        return CommonConstants::COMMON_SUCCESS;
#else
        IOTC_LOGE("StartConfigureNetwork: SCAN_WIFI requires IOTC_WIFI_SUPPORT");
        callback->OnResult(CommonConstants::COMMON_NOT_SUPPORT, "", "wifi support is unavailable");
        return CommonConstants::COMMON_NOT_SUPPORT;
#endif
    }
    if (params.connectType == ScanAttribute::SCAN_COAP) {
        DeviceManagerImpl::GetInstance().StartCoapConfigNet(params, deviceInfo, callback);
        return CommonConstants::COMMON_SUCCESS;
    }
    IOTC_LOGE("StartConfigureNetwork: unsupported connectType=%{public}d", params.connectType);
    callback->OnResult(CommonConstants::COMMON_NOT_SUPPORT, "", "unsupported connectType");
    return CommonConstants::COMMON_NOT_SUPPORT;
}
#endif

#ifdef IOTC_BLE_SUPPORT
int32_t IotDeviceControlAdapter::StartConnectBleDevice(const IotCustomInfoParam& params, std::shared_ptr<BaseCallback> callback)
{
    IOTC_LOGI("StartConnectBleDevice");

    if (!ValidateUdid(params.udid)) {
        IOTC_LOGE("StartConnectBleDevice: invalid param udid");
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid param udid");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    if (params.pinCode.empty()) {
        IOTC_LOGE("StartConnectBleDevice: invalid param pinCode");
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid param pinCode");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    DeviceInfo deviceInfo;
    if (!GetDeviceInfo(params.udid, deviceInfo)) {
        IOTC_LOGE("StartConnectBleDevice: device info is null");
        callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED, "", "Device Not Connected");
        return CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED;
    }
    DeviceManagerImpl::GetInstance().ConnectIotBleDevice(params, deviceInfo, callback);

    return CommonConstants::COMMON_SUCCESS;
}
#endif

#ifdef IOTC_WIFI_SUPPORT
int32_t IotDeviceControlAdapter::StartConnectWifiDevice(const IotCustomInfoParam& params, std::shared_ptr<BaseCallback> callback)
{
    IOTC_LOGI("StartConnectWifiDevice");

    if (!ValidateUdid(params.udid) || params.pinCode.empty()) {
        IOTC_LOGE("StartConnectWifiDevice: invalid param udid or pinCode");
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid param udid or pinCode");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    DeviceInfo deviceInfo;
    if (!GetDeviceInfo(params.udid, deviceInfo)) {
        IOTC_LOGE("StartConnectWifiDevice: device info is null");
        callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED, "", "Device Not Connected");
        return CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED;
    }
    DeviceManagerImpl::GetInstance().ConnectIotWifiDevice(params, deviceInfo, callback);

    return CommonConstants::COMMON_SUCCESS;
}
#endif

#ifdef IOTC_COAP_SUPPORT
int32_t IotDeviceControlAdapter::StartConnectCoapDevice(const IotCustomInfoParam& params, std::shared_ptr<BaseCallback> callback)
{
    IOTC_LOGI("StartConnectCoapDevice");

    if (!ValidateUdid(params.udid)) {
        IOTC_LOGE("StartConnectCoapDevice: invalid param udid");
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid param udid");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    DeviceInfo deviceInfo;
    if (!GetDeviceInfo(params.udid, deviceInfo)) {
        IOTC_LOGE("StartConnectCoapDevice: device info is null");
        callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED, "", "Device Not Connected");
        return CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED;
    }

    DeviceManagerImpl::GetInstance().ConnectIotCoapDevice(params, deviceInfo, callback);

    return CommonConstants::COMMON_SUCCESS;
}
#endif

int32_t IotDeviceControlAdapter::Subscribe(const std::string& udid, uint32_t connectType,
    uint32_t subscribeType, std::shared_ptr<BaseCallback> callback)
{
    IOTC_LOGI("Subscribe udid=%{public}s connectType=%{public}u subscribeType=%{public}u",
        udid.c_str(), connectType, subscribeType);
    if (!callback) {
        IOTC_LOGE("Subscribe: callback is null");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    if (!ValidateUdid(udid)) {
        IOTC_LOGE("Subscribe: invalid param udid");
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid param udid");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    if (!IsValidSubscribeType(subscribeType)) {
        IOTC_LOGE("Subscribe: invalid subscribeType");
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid subscribeType");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    DeviceInfo deviceInfo;
    if (!GetDeviceInfo(udid, deviceInfo)) {
        IOTC_LOGE("Subscribe: device info is null");
        callback->OnResult(CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED, "", "Device Not Connected");
        return CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED;
    }
    if (connectType == ScanAttribute::SCAN_BLUETOOTH) {
#ifdef IOTC_BLE_SUPPORT
        std::string tag = udid + "_" + std::to_string(subscribeType);
        DeviceManagerImpl::GetInstance().SubscribeBleEvent(tag, deviceInfo.mac, deviceInfo.prodId, callback);
#else
        callback->OnResult(CommonConstants::COMMON_NOT_SUPPORT, "", "ble not supported");
        return CommonConstants::COMMON_NOT_SUPPORT;
#endif
#ifdef IOTC_COAP_SUPPORT
#ifdef IOTC_WIFI_SUPPORT
    } else if (connectType == ScanAttribute::SCAN_WIFI || connectType == ScanAttribute::SCAN_COAP) {
#else
    } else if (connectType == ScanAttribute::SCAN_COAP) {
#endif
        if (subscribeType == CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT) {
            DeviceManagerImpl::GetInstance().SubscribeCoapEvent(deviceInfo, connectType, callback);
        } else if (subscribeType == CommonConstants::SUBSCRIBE_TYPE_STATE_REPORT) {
            DeviceManagerImpl::GetInstance().SubscribeCoapConnectStateEvent(deviceInfo, connectType, callback);
        }
#endif
    } else {
        IOTC_LOGE("Subscribe: invalid connectType");
        callback->OnResult(CommonConstants::COMMON_PARAMETER_INVALID, "", "invalid connectType");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotDeviceControlAdapter::Unsubscribe(const std::string& udid, uint32_t connectType,
    uint32_t subscribeType)
{
    if (!IsValidSubscribeType(subscribeType)) {
        IOTC_LOGE("Unsubscribe: invalid subscribeType");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    DeviceInfo deviceInfo;
    if (!GetDeviceInfo(udid, deviceInfo)) {
        IOTC_LOGE("Subscribe: device info is null");
        return CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED;
    }
    if (connectType == ScanAttribute::SCAN_BLUETOOTH) {
#ifdef IOTC_BLE_SUPPORT
        std::string tag = udid + "_" + std::to_string(subscribeType);
        DeviceManagerImpl::GetInstance().UnsubscribeBleEvent(tag, deviceInfo.mac);
#else
        return CommonConstants::COMMON_NOT_SUPPORT;
#endif
#ifdef IOTC_COAP_SUPPORT
#ifdef IOTC_WIFI_SUPPORT
    } else if (connectType == ScanAttribute::SCAN_WIFI || connectType == ScanAttribute::SCAN_COAP) {
#else
    } else if (connectType == ScanAttribute::SCAN_COAP) {
#endif
        if (subscribeType == CommonConstants::SUBSCRIBE_TYPE_DATA_REPORT) {
            DeviceManagerImpl::GetInstance().UnsubscribeCoapEvent(connectType);
        } else if (subscribeType == CommonConstants::SUBSCRIBE_TYPE_STATE_REPORT) {
            DeviceManagerImpl::GetInstance().UnSubscribeCoapConnectStateEvent(connectType);
        }
#endif
    } else {
        IOTC_LOGE("Unsubscribe: invalid connectType");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotDeviceControlAdapter::DisconnectDevice(const std::string& udid, uint32_t connectType)
{
    IOTC_LOGI("DisconnectDevice udid = %{public}s", udid.c_str());

    if (!ValidateUdid(udid)) {
        IOTC_LOGE("DisconnectDevice: invalid param udid");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }

    DeviceInfo deviceInfo;
    if (!GetDeviceInfo(udid, deviceInfo)) {
        IOTC_LOGE("DisconnectDevice: device info is null");
        return CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED;
    }

    if (connectType == ScanAttribute::SCAN_BLUETOOTH) {
#ifdef IOTC_BLE_SUPPORT
        DeviceManagerImpl::GetInstance().DisconnectBleDevice(deviceInfo.mac);
#else
        return CommonConstants::COMMON_NOT_SUPPORT;
#endif
#ifdef IOTC_WIFI_SUPPORT
    } else if (connectType == ScanAttribute::SCAN_WIFI) {
        DeviceManagerImpl::GetInstance().ReleaseWifiConnect(udid);
#endif
#ifdef IOTC_COAP_SUPPORT
    } else if (connectType == ScanAttribute::SCAN_COAP) {
        DeviceManagerImpl::GetInstance().ReleaseCoapConnect(udid);
#endif
    } else {
        IOTC_LOGE("DisconnectDevice: invalid connectType");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    return CommonConstants::COMMON_SUCCESS;
}


bool IotDeviceControlAdapter::ParseCommandJsonToIotCustomInfoParam(const std::string& json,
    IotCustomInfoParam& params)
{
    IotcJsonObject* jsonObj = IotcJsonObject::Parse(json);
    if (jsonObj == nullptr || jsonObj->GetJsonObject() == nullptr) {
        IOTC_LOGE("ParseCommandJsonToIotCustomInfoParam parse json failed");
        if (jsonObj != nullptr) delete jsonObj;
        return false;
    }
    params.udid = jsonObj->GetString(CommonConstants::UDID);
    params.serviceName = jsonObj->GetString(CommonConstants::SERVICE_NAME);
    params.body = jsonObj->GetString(CommonConstants::BODY);
    params.connectType = jsonObj->GetNumber(CommonConstants::CONNECT_TYPE, -1);
    jsonObj->DeleteJson();
    delete jsonObj;
    return true;
}

int32_t IotDeviceControlAdapter::StartSendCommand(const std::string& paramsStr, std::shared_ptr<BaseCallback> callback)
{
    IOTC_LOGI("StartSendCommand params = %{public}s", paramsStr.c_str());
    IotCustomInfoParam cmdParams;
    if (!ParseCommandJsonToIotCustomInfoParam(paramsStr, cmdParams)) {
        IOTC_LOGE("StartSendCommand parse json failed");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    DeviceInfo deviceInfo;
    if (!GetDeviceInfo(cmdParams.udid, deviceInfo)) {
        IOTC_LOGE("StartSendCommand: device info is null");
        return CommonConstants::IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED;
    }
    int32_t ret;
    if (cmdParams.connectType == ScanAttribute::SCAN_BLUETOOTH) {
#ifdef IOTC_BLE_SUPPORT
        ret = StartSendBleCommand(cmdParams, deviceInfo, callback);
#else
        if (callback) {
            callback->OnResult(CommonConstants::COMMON_NOT_SUPPORT, "", "ble not supported");
        }
        ret = CommonConstants::COMMON_NOT_SUPPORT;
#endif
#ifdef IOTC_COAP_SUPPORT
#ifdef IOTC_WIFI_SUPPORT
    } else if (cmdParams.connectType == ScanAttribute::SCAN_WIFI ||
        cmdParams.connectType == ScanAttribute::SCAN_COAP) {
#else
    } else if (cmdParams.connectType == ScanAttribute::SCAN_COAP) {
#endif
        ret = StartSendCoapCommand(cmdParams, deviceInfo, callback);
#endif
    } else {
        IOTC_LOGE("StartSendCommand invalid connectType");
        ret = CommonConstants::COMMON_PARAMETER_INVALID;
    }
    return ret;
}

#ifdef IOTC_BLE_SUPPORT
int32_t IotDeviceControlAdapter::StartSendBleCommand(const IotCustomInfoParam& params, const DeviceInfo& deviceInfo,
    std::shared_ptr<BaseCallback> callback)
{
    (void)deviceInfo;
    IOTC_LOGI("StartSendBleCommand");
    DeviceManagerImpl::GetInstance().SendIotBleCommand(params, callback);

    return CommonConstants::COMMON_SUCCESS;
}
#endif

#ifdef IOTC_COAP_SUPPORT
int32_t IotDeviceControlAdapter::StartSendCoapCommand(const IotCustomInfoParam& params, const DeviceInfo& deviceInfo,
    std::shared_ptr<BaseCallback> callback)
{
    IOTC_LOGI("StartSendCoapCommand");
    DeviceManagerImpl::GetInstance().SendIotCoapCommand(params, deviceInfo, callback);
    return CommonConstants::COMMON_SUCCESS;
}
#endif


} // namespace IotcManagement
} // namespace OHOS
