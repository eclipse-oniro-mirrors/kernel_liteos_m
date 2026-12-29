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
#include <chrono>
#include <thread>
#include <utility>

#include "iotc_log.h"
#include "local_coap_server.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {
namespace {
    CoapServerStatus ToServerStatus(int32_t status)
    {
        return static_cast<CoapServerStatus>(status);
    }
}

LocalCoapServer::LocalCoapServer(const std::string& ip, int32_t port)
    : ipAddress_(ip),
      port_(port),
      coapServer_(std::unique_ptr<CoapServer>(new CoapServer()))
{
    IOTC_LOGI("ctor ip:%{public}s port:%{public}d", ipAddress_.c_str(), port_);
    if (coapServer_ == nullptr) {
        IOTC_LOGE("ctor failed to create CoapServer");
    }
}

LocalCoapServer::~LocalCoapServer()
{
    if (coapServer_ != nullptr) {
        coapServer_->Stop();
        coapServer_.reset();
    }
}

std::string LocalCoapServer::MakeResKey(CoapRequestMethod method, const std::string& interfaceName) const
{
    std::string key = std::to_string(static_cast<int32_t>(method));
    key += interfaceName;
    return key;
}

int32_t LocalCoapServer::Start(int32_t timeout)
{
    IOTC_LOGI("start server");

    if (coapServer_ == nullptr) {
        IOTC_LOGE("start failed: coapServer null");
        return CommonConstants::COMMON_FAILED;
    }

    int32_t ret = coapServer_->SetAddr(ipAddress_, std::to_string(port_));
    if (ret != 0) {
        IOTC_LOGE("SetAddr failed ret:%{public}d", ret);
        Stop();
        return CommonConstants::IOTC_CONNECT_ERR_COAP_SERVER_START;
    }

    ret = coapServer_->Start();
    if (ret != 0) {
        IOTC_LOGE("start failed ret:%{public}d", ret);
        Stop();
        return CommonConstants::IOTC_CONNECT_ERR_COAP_SERVER_START;
    }

    int32_t elapsed = 0;
    while (elapsed < timeout) {
        if (ToServerStatus(coapServer_->GetStatus()) == CoapServerStatus::STATUS_RUNNING) {
            return CommonConstants::COMMON_SUCCESS;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(CoapCommon::COAP_SERVER_POLL_PERIOD_MS));
        elapsed += CoapCommon::COAP_SERVER_POLL_PERIOD_MS;
    }
    IOTC_LOGW("start timeout");
    return CommonConstants::COMMON_TIMEOUT;
}

int32_t LocalCoapServer::Stop(int32_t timeout)
{
    IOTC_LOGI("stop server");

    {
        std::lock_guard<std::mutex> lock(stateMtx_);
        resourceIds_.clear();
        removedResIds_.clear();
        callbacks_.clear();
    }

    if (coapServer_ == nullptr) {
        return CommonConstants::COMMON_SUCCESS;
    }

    int32_t ret = coapServer_->Stop();
    if (ret != 0) {
        IOTC_LOGE("stop failed ret:%{public}d", ret);
        return CommonConstants::COMMON_FAILED;
    }

    int32_t elapsed = 0;
    while (elapsed < timeout) {
        if (ToServerStatus(coapServer_->GetStatus()) == CoapServerStatus::STATUS_STOPPED) {
            return CommonConstants::COMMON_SUCCESS;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(CoapCommon::COAP_SERVER_POLL_PERIOD_MS));
        elapsed += CoapCommon::COAP_SERVER_POLL_PERIOD_MS;
    }
    IOTC_LOGW("stop timeout");
    return CommonConstants::COMMON_TIMEOUT;
}

int32_t LocalCoapServer::GetStatus() const
{
    if (coapServer_ == nullptr) {
        IOTC_LOGW("getStatus: coapServer null");
        return -1;
    }
    return coapServer_->GetStatus();
}

void LocalCoapServer::AddResource(CoapRequestMethod method, const std::string& interfaceName,
                                  CoapRequestCallback callback)
{
    if (coapServer_ == nullptr || interfaceName.empty()) {
        IOTC_LOGE("AddResource invalid args");
        return;
    }

    std::string resKey = MakeResKey(method, interfaceName);

    {
        std::lock_guard<std::mutex> lock(stateMtx_);
        if (removedResIds_.find(resKey) != removedResIds_.end()) {
            IOTC_LOGI("AddResource Add Again %{public}s", resKey.c_str());
            resourceIds_.insert(resKey);
            removedResIds_.erase(resKey);
            return;
        }
    }

    if (method != CoapRequestMethod::GET && method != CoapRequestMethod::POST) {
        IOTC_LOGW("AddResource warn method:%{public}d", static_cast<int32_t>(method));
        return;
    }

    bool firstRegister = false;
    {
        std::lock_guard<std::mutex> lock(stateMtx_);
        if (callbacks_.find(interfaceName) == callbacks_.end()) {
            firstRegister = true;
        }
        callbacks_[interfaceName] = std::move(callback);
    }

    if (firstRegister) {
        int32_t ret = coapServer_->AddResource(interfaceName);
        if (ret != 0) {
            IOTC_LOGE("AddResource AddResource failed uri:%{public}s ret:%{public}d",
                      interfaceName.c_str(), ret);
            std::lock_guard<std::mutex> lock(stateMtx_);
            callbacks_.erase(interfaceName);
            return;
        }
        auto dispatcher = [this, interfaceName](const std::string& payload, const std::string& srcIp)
            -> std::string {
            (void)srcIp;
            return this->DispatchRequest(interfaceName, std::string(), payload);
        };
        coapServer_->SetResourceHandler(interfaceName, dispatcher);
    }

    {
        std::lock_guard<std::mutex> lock(stateMtx_);
        resourceIds_.insert(resKey);
    }
    IOTC_LOGI("AddResource %{public}s success", resKey.c_str());
}

void LocalCoapServer::RemoveResource(CoapRequestMethod method, const std::string& interfaceName)
{
    if (coapServer_ == nullptr) {
        IOTC_LOGW("RemoveResource: coapServer null");
        return;
    }
    std::string resKey = MakeResKey(method, interfaceName);
    std::lock_guard<std::mutex> lock(stateMtx_);
    if (resourceIds_.find(resKey) != resourceIds_.end()) {
        IOTC_LOGI("RemoveResource %{public}s", resKey.c_str());
        resourceIds_.erase(resKey);
        removedResIds_.insert(resKey);
    } else {
        IOTC_LOGI("RemoveResource does not exist %{public}s", resKey.c_str());
    }
}

std::string LocalCoapServer::DispatchRequest(const std::string& interfaceName,
                                             const std::string& options,
                                             const std::string& value)
{
    CoapRequestCallback cb;
    bool stillActive = false;
    {
        std::lock_guard<std::mutex> lock(stateMtx_);
        auto it = callbacks_.find(interfaceName);
        if (it != callbacks_.end()) {
            cb = it->second;
        }
        std::string getKey = std::to_string(static_cast<int32_t>(CoapRequestMethod::GET)) + interfaceName;
        std::string postKey = std::to_string(static_cast<int32_t>(CoapRequestMethod::POST)) + interfaceName;
        if (resourceIds_.find(getKey) != resourceIds_.end() ||
            resourceIds_.find(postKey) != resourceIds_.end()) {
            stillActive = true;
        }
    }
    if (!stillActive) {
        IOTC_LOGW("DispatchRequest interface null: %{public}s", interfaceName.c_str());
        return std::string();
    }
    if (!cb) {
        IOTC_LOGW("DispatchRequest no callback: %{public}s", interfaceName.c_str());
        return std::string();
    }
    LocalCoapResponse rsp = cb(options, value);
    return rsp.responseData;
}

} // namespace IotcManagement
} // namespace OHOS