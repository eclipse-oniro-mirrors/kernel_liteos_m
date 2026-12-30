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

#ifndef IOTC_MANAGEMENT_CALLBACK_H
#define IOTC_MANAGEMENT_CALLBACK_H

#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <map>
#include "iotc_management_def.h"
#include "iotc_management_device.h"

namespace OHOS {
namespace IotcManagement {

class ConnectSession;

/*
 * 有意偏离上游（见 docs/api.md「与上游接口的差异」）：上游 OnEvent 只有
 * (eventName, data)，不携带来源设备；同一观察者挂到多个设备的会话上时无法
 * 区分来源。这里在回调里带上设备标识 udid，满足"订阅设备上报"的接口要求。
 */
class EventObserver {
public:
    virtual ~EventObserver() = default;
    virtual void OnEvent(const std::string& udid, const std::string& eventName,
        const std::string& data) = 0;
};

class ConnectStateObserver {
public:
    virtual ~ConnectStateObserver() = default;
    virtual void OnConnectStateChanged(ConnectState connectState) = 0;
};

class DeviceScanCallback {
public:
    virtual ~DeviceScanCallback() = default;
    virtual void OnDeviceDiscovered(const std::vector<DeviceInfo>& scanResult) = 0;
    virtual void OnDeviceDiscoveryFinished() = 0;
    virtual void OnFailure(int32_t errorCode, const std::string& msg) = 0;
};

class OneDeviceScanCallback {
public:
    virtual ~OneDeviceScanCallback() = default;
    virtual void OnDeviceDiscovered(const DeviceInfo& scanResult) = 0;
};

class DeviceConnectCallback {
public:
    virtual ~DeviceConnectCallback() = default;
    virtual void OnDeviceConnect(std::shared_ptr<ConnectSession> session) = 0;
    virtual void OnFailure(int32_t errorCode, const std::string& msg) = 0;
};

struct DeviceScanCallbackImpl : public DeviceScanCallback {
    std::function<void(const std::vector<DeviceInfo>& scanResult)> onDeviceDiscovered;
    std::function<void()> onDeviceDiscoveryFinished;
    std::function<void(int32_t errorCode, const std::string& msg)> onFailure;

    void OnDeviceDiscovered(const std::vector<DeviceInfo>& scanResult) override {
        if (onDeviceDiscovered) {
            onDeviceDiscovered(scanResult);
        }
    }

    void OnDeviceDiscoveryFinished() override {
        if (onDeviceDiscoveryFinished) {
            onDeviceDiscoveryFinished();
        }
    }

    void OnFailure(int32_t errorCode, const std::string& msg) override {
        if (onFailure) {
            onFailure(errorCode, msg);
        }
    }
};

struct OneDeviceScanCallbackImpl : public OneDeviceScanCallback {
    std::function<void(const DeviceInfo& scanResult)> onDeviceDiscovered;

    void OnDeviceDiscovered(const DeviceInfo& scanResult) override {
        if (onDeviceDiscovered) {
            onDeviceDiscovered(scanResult);
        }
    }
};


class IDeviceSubscribeCallback {
public:
    virtual ~IDeviceSubscribeCallback() = default;
    virtual void OnDataChange(const std::string& eventName, const std::string& value) = 0;
    virtual void OnStateChange(const std::string& eventName, uint32_t value) = 0;
    virtual void OnFailed(const int32_t errorCode) = 0;
};

struct DeviceSubscribeCallbackImpl : public IDeviceSubscribeCallback {
    std::function<void(const std::string& eventName, const std::string& value)> onDataChangeFunc;
    std::function<void(const std::string& eventName, uint32_t value)> onStateChangeFunc;
    std::function<void(const int32_t errorCode)> onFailedFunc;
    void OnDataChange(const std::string& eventName, const std::string& value) override
    {
        if (onDataChangeFunc) {
            onDataChangeFunc(eventName, value);
        }
    }

    void OnStateChange(const std::string& eventName, uint32_t value) override
    {
        if (onStateChangeFunc) {
            onStateChangeFunc(eventName, value);
        }
    }

    void OnFailed(const int32_t errorCode) override
    {
        if (onFailedFunc) {
            onFailedFunc(errorCode);
        }
    }
};

class BaseCallback {
public:
    virtual ~BaseCallback() = default;
    virtual void OnResult(int32_t code, const std::string& data, const std::string& msg) = 0;
};

struct BaseCallbackImpl : public BaseCallback {
    std::function<void(int32_t code, const std::string& data, const std::string& msg)> onResultFunc;
    void OnResult(int32_t code, const std::string& data, const std::string& msg) override
    {
        if (onResultFunc) {
            onResultFunc(code, data, msg);
        }
    }
};

class DeviceNetConfigCallback {
public:
    virtual ~DeviceNetConfigCallback() = default;
    virtual void OnStatus(int32_t status, const std::string& data) = 0;
    virtual void OnSuccess(const std::string& data) = 0;
    virtual void OnFailed(int32_t errorCode, const std::string& msg) = 0;
};

struct DeviceNetConfigCallbackImpl : public DeviceNetConfigCallback {
    std::function<void(int32_t status, const std::string& data)> onStatusFunc;
    std::function<void(const std::string& data)> onSuccessFunc;
    std::function<void(int32_t errorCode, const std::string& msg)> onFailedFunc;

    void OnStatus(int32_t status, const std::string& data) override
    {
        if (onStatusFunc) {
            onStatusFunc(status, data);
        }
    }

    void OnSuccess(const std::string& data) override
    {
        if (onSuccessFunc) {
            onSuccessFunc(data);
        }
    }

    void OnFailed(int32_t errorCode, const std::string& msg) override
    {
        if (onFailedFunc) {
            onFailedFunc(errorCode, msg);
        }
    }
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_MANAGEMENT_CALLBACK_H
