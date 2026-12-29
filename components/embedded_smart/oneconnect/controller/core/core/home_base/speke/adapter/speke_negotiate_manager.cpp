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

#include "speke_negotiate_manager.h"
#include "speke_transfer_factory.h"
#include "iotc_log.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

SpekeNegotiateManager::SpekeNegotiateManager()
    : mSpekeNegotiate_(nullptr)
{
}

void SpekeNegotiateManager::Start(std::shared_ptr<SpekeRequest> spekeRequest,
    std::shared_ptr<ResultCallback> callback, std::shared_ptr<AdvBleRequest> request)
{
    uint64_t generation = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        generation = generation_;
    }
    if (!callback) {
        IOTC_LOGW("SpekeNegotiateManager::Start callback is null");
        return;
    }

    if (!spekeRequest) {
        IOTC_LOGW("SpekeNegotiateManager::Start spekeRequest is null");
        callback->OnFailure(CommonConstants::COMMON_FAILED);
        return;
    }

    std::shared_ptr<SpekeTransferLayer> spekeTransferLayer = SpekeTransferFactory::GetSpekeTransferLayer(spekeRequest, request);
    if (!spekeTransferLayer) {
        IOTC_LOGW("SpekeNegotiateManager::Start spekeTransferLayer is null");
        callback->OnFailure(CommonConstants::COMMON_FAILED);
        return;
    }

    auto adapter = std::make_shared<SpekeNegotiateAdapter>(spekeTransferLayer, spekeRequest->GetProtocolType());
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (generation != generation_) {
            return;
        }
        mSpekeNegotiate_ = adapter;
    }
    adapter->StartSpekeNegotiate(spekeRequest, callback);
}

std::string SpekeNegotiateManager::GetSessionId() const
{
    std::shared_ptr<SpekeNegotiateAdapter> adapter;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        adapter = mSpekeNegotiate_;
    }
    if (!adapter) {
        return "";
    }
    return adapter->GetSessionId();
}

void SpekeNegotiateManager::Clear()
{
    IOTC_LOGI("SpekeNegotiateManager::Clear");

    std::shared_ptr<SpekeNegotiateAdapter> adapter;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++generation_;
        adapter = std::move(mSpekeNegotiate_);
    }
    if (!adapter) {
        IOTC_LOGW("SpekeNegotiateManager::Clear mSpekeNegotiate_ is null");
        return;
    }

    adapter->StopSpekeNegotiate();
}

std::vector<uint8_t> SpekeNegotiateManager::DecryptData(const std::vector<uint8_t>& data)
{
    if (data.empty()) {
        IOTC_LOGW("SpekeNegotiateManager::DecryptData data is null");
        return std::vector<uint8_t>();
    }

    std::shared_ptr<SpekeNegotiateAdapter> adapter;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        adapter = mSpekeNegotiate_;
    }
    if (!adapter) {
        IOTC_LOGW("SpekeNegotiateManager::DecryptData mSpekeNegotiate_ is null");
        return std::vector<uint8_t>();
    }

    return adapter->DecryptData(data);
}

std::vector<uint8_t> SpekeNegotiateManager::EncryptData(const std::vector<uint8_t>& data)
{
    if (data.empty()) {
        IOTC_LOGW("SpekeNegotiateManager::EncryptData data is null");
        return std::vector<uint8_t>();
    }

    std::shared_ptr<SpekeNegotiateAdapter> adapter;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        adapter = mSpekeNegotiate_;
    }
    if (!adapter) {
        IOTC_LOGW("SpekeNegotiateManager::EncryptData mSpekeNegotiate_ is null");
        return std::vector<uint8_t>();
    }

    return adapter->EncryptData(data);
}

} // namespace IotcManagement
} // namespace OHOS
