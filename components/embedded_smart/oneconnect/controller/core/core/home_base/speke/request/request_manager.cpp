/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#include "request_manager.h"
#include "request_base.h"
#include "iotc_log.h"
#include "return_code.h"

namespace OHOS {
namespace IotcManagement {

RequestManager& RequestManager::GetInstance()
{
    static RequestManager instance;
    return instance;
}

int32_t RequestManager::AddRequest(const std::string& sessionId, std::shared_ptr<RequestBase> request)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (requestMap_.find(sessionId) != requestMap_.end()) {
        IOTC_LOGW("RequestManager::AddRequest session already exists: %{public}s", sessionId.c_str());
        return ReturnCode::CONFLICT_REQUEST;
    }
    requestMap_[sessionId] = request;
    IOTC_LOGI("RequestManager::AddRequest add request: %{public}s", sessionId.c_str());
    return ReturnCode::REQUEST_ACCEPTED;
}

std::shared_ptr<RequestBase> RequestManager::GetRequest(const std::string& sessionId) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = requestMap_.find(sessionId);
    if (it == requestMap_.end()) {
        IOTC_LOGW("RequestManager::GetRequest request not found: %{public}s", sessionId.c_str());
        return nullptr;
    }
    return it->second;
}

int32_t RequestManager::DeleteRequest(const std::string& sessionId)
{
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = requestMap_.find(sessionId);
    if (it == requestMap_.end()) {
        IOTC_LOGW("RequestManager::DeleteRequest request not found: %{public}s", sessionId.c_str());
        return ReturnCode::REQUEST_NOT_FOUND;
    }
    requestMap_.erase(it);
    IOTC_LOGI("RequestManager::DeleteRequest delete request: %{public}s", sessionId.c_str());
    return ReturnCode::SUCCESS;
}

std::string RequestManager::GetOnlyRequestSessionId() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (requestMap_.size() != 1) {
        return "";
    }
    return requestMap_.begin()->first;
}

void RequestManager::Clear()
{
    std::lock_guard<std::mutex> lock(mutex_);
    requestMap_.clear();
}

} // namespace IotcManagement
} // namespace OHOS
