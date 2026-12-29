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

#ifndef REQUEST_MANAGER_H
#define REQUEST_MANAGER_H

#include <string>
#include <map>
#include <memory>
#include <mutex>

namespace OHOS {
namespace IotcManagement {

class RequestBase;

class RequestManager {
public:
    static RequestManager& GetInstance();

    int32_t AddRequest(const std::string& sessionId, std::shared_ptr<RequestBase> request);

    std::shared_ptr<RequestBase> GetRequest(const std::string& sessionId) const;

    int32_t DeleteRequest(const std::string& sessionId);

    std::string GetOnlyRequestSessionId() const;

    void Clear();

private:
    RequestManager() = default;
    ~RequestManager() = default;

    std::map<std::string, std::shared_ptr<RequestBase>> requestMap_;
    mutable std::mutex mutex_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // REQUEST_MANAGER_H
