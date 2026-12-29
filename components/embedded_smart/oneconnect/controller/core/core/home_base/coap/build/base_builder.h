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

#ifndef BASE_BUILDER_H
#define BASE_BUILDER_H

#include <string>
#include <vector>
#include <memory>
#include "iotc_coap_constant.h"
#include "base_entity_model.h"
#include "coap_client.h"

namespace OHOS {
namespace IotcManagement {

class BaseBuilder {
public:
    virtual ~BaseBuilder() = default;

    virtual std::string GetServer() const;
    virtual void SetServer(const std::string& server);
    virtual int32_t GetPort() const;
    virtual void SetPort(int32_t port);
    virtual std::string GetUri() const;
    virtual void SetUri(const std::string& uri);
    virtual int32_t GetDefaultTimeout() const;
    virtual void SetDefaultTimeout(int32_t timeout);
    virtual std::vector<int32_t> GetKnownOptions() const;
    virtual void SetKnownOptions(const std::vector<int32_t>& options);
    virtual std::vector<std::pair<int32_t, std::string>> GetOptions() const;
    virtual void SetOptions(const std::vector<std::pair<int32_t, std::string>>& options);
    virtual CoapBlockMode GetBlockMode() const;
    virtual void SetBlockMode(CoapBlockMode mode);
    virtual std::vector<uint8_t> GetToken() const;
    virtual void SetToken(const std::vector<uint8_t>& token);
    virtual std::vector<uint8_t> GetMid() const;
    virtual void SetMid(const std::vector<uint8_t>& mid);

protected:
    std::string server_ = CoapCommon::MULTICAST_ADDRESS;
    int32_t port_ = CoapCommon::DEFAULT_COAP_PORT;
    std::string uri_;
    int32_t defaultTimeout_ = CoapCommon::DEFAULT_COAP_TIMEOUT;
    std::vector<int32_t> knownOptions_;
    std::vector<std::pair<int32_t, std::string>> options_;
    CoapBlockMode blockMode_ = CoapBlockMode::BLOCK_USE_LIBCOAP;
    std::vector<uint8_t> token_;
    std::vector<uint8_t> mid_;
};

class CoapInfoBuilder : public BaseBuilder {
public:
    virtual ~CoapInfoBuilder() = default;

    CoapRequestMethod GetMethod() const;
    void SetMethod(CoapRequestMethod method);
    ContentFormat GetFormat() const;
    void SetFormat(ContentFormat format);
    std::string GetRequest() const;
    void SetRequest(const std::string& request);
    std::vector<uint8_t> GetRequestBinary() const;
    void SetRequestBinary(const std::vector<uint8_t>& request);

    virtual std::string MakeRequest();
    virtual std::shared_ptr<BaseEntityModel> MakeResponse(const std::string& stream);

protected:
    CoapRequestMethod method_ = CoapRequestMethod::POST;
    ContentFormat format_ = ContentFormat::JSON;
    std::string request_;
    std::vector<uint8_t> requestBinary_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // BASE_BUILDER_H
