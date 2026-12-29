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

#include "base_builder.h"

namespace OHOS {
namespace IotcManagement {

std::string BaseBuilder::GetServer() const
{
    return server_;
}

void BaseBuilder::SetServer(const std::string& server)
{
    server_ = server;
}

int32_t BaseBuilder::GetPort() const
{
    return port_;
}

void BaseBuilder::SetPort(int32_t port)
{
    port_ = port;
}

std::string BaseBuilder::GetUri() const
{
    return uri_;
}

void BaseBuilder::SetUri(const std::string& uri)
{
    uri_ = uri;
}

int32_t BaseBuilder::GetDefaultTimeout() const
{
    return defaultTimeout_;
}

void BaseBuilder::SetDefaultTimeout(int32_t timeout)
{
    defaultTimeout_ = timeout;
}

std::vector<int32_t> BaseBuilder::GetKnownOptions() const
{
    return knownOptions_;
}

void BaseBuilder::SetKnownOptions(const std::vector<int32_t>& options)
{
    knownOptions_ = options;
}

std::vector<std::pair<int32_t, std::string>> BaseBuilder::GetOptions() const
{
    return options_;
}

void BaseBuilder::SetOptions(const std::vector<std::pair<int32_t, std::string>>& options)
{
    options_ = options;
}

CoapBlockMode BaseBuilder::GetBlockMode() const
{
    return blockMode_;
}

void BaseBuilder::SetBlockMode(CoapBlockMode mode)
{
    blockMode_ = mode;
}

std::vector<uint8_t> BaseBuilder::GetToken() const
{
    return token_;
}

void BaseBuilder::SetToken(const std::vector<uint8_t>& token)
{
    token_ = token;
}

std::vector<uint8_t> BaseBuilder::GetMid() const
{
    return mid_;
}

void BaseBuilder::SetMid(const std::vector<uint8_t>& mid)
{
    mid_ = mid;
}

CoapRequestMethod CoapInfoBuilder::GetMethod() const
{
    return method_;
}

void CoapInfoBuilder::SetMethod(CoapRequestMethod method)
{
    method_ = method;
}

ContentFormat CoapInfoBuilder::GetFormat() const
{
    return format_;
}

void CoapInfoBuilder::SetFormat(ContentFormat format)
{
    format_ = format;
}

std::string CoapInfoBuilder::GetRequest() const
{
    return request_;
}

void CoapInfoBuilder::SetRequest(const std::string& request)
{
    request_ = request;
}

std::vector<uint8_t> CoapInfoBuilder::GetRequestBinary() const
{
    return requestBinary_;
}

void CoapInfoBuilder::SetRequestBinary(const std::vector<uint8_t>& request)
{
    requestBinary_ = request;
}

std::string CoapInfoBuilder::MakeRequest()
{
    if (format_ == ContentFormat::BINARY) {
        return "";
    }
    return request_;
}

std::shared_ptr<BaseEntityModel> CoapInfoBuilder::MakeResponse(const std::string& stream)
{
    auto model = std::make_shared<BaseEntityModel>();
    model->responseData = stream;
    return model;
}

} // namespace IotcManagement
} // namespace OHOS
