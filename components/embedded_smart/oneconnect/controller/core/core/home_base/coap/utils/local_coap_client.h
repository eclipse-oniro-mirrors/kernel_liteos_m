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

#ifndef LOCAL_COAP_CLIENT_H
#define LOCAL_COAP_CLIENT_H

#include <string>
#include <memory>
#include <functional>
#include "base_builder.h"
#include "coap_client.h"

namespace OHOS {
namespace IotcManagement {

// Returns one stable controller identity for local-control discovery and
// session creation. The value is persisted when KV support is available.
std::string GetLocalCoapPuuid();

class MyCoapClient : public CoapClient {
public:
    explicit MyCoapClient(std::shared_ptr<CoapInfoBuilder> builder);
    ~MyCoapClient() = default;

    void Get(std::function<void(const CoapResponse&)> callback);
    void Post(const std::string& payload, ContentFormat format, std::function<void(const CoapResponse&)> callback);

private:
    std::string BuildUrl();

    std::string server_;
    int32_t port_;
    std::string uri_;
    CoapRequestType reqType_;
};

class LocalCoapClient {
public:
    LocalCoapClient();
    ~LocalCoapClient();

    void Discover(std::shared_ptr<CoapInfoBuilder> builder,
        std::function<void(std::shared_ptr<BaseEntityModel>)> callback);

    void Get(std::shared_ptr<CoapInfoBuilder> builder,
        std::function<void(std::shared_ptr<BaseEntityModel>)> callback);

    void Post(std::shared_ptr<CoapInfoBuilder> builder,
        std::function<void(std::shared_ptr<BaseEntityModel>)> callback);
};

} // namespace IotcManagement
} // namespace OHOS

#endif // LOCAL_COAP_CLIENT_H
