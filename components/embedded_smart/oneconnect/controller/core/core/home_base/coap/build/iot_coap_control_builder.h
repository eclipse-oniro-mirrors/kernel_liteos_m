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

#ifndef IOT_COAP_CONTROL_BUILDER_H
#define IOT_COAP_CONTROL_BUILDER_H

#include <string>
#include <memory>
#include <vector>
#include <utility>
#include "base_builder.h"
#include "speke_message_cryptor.h"

namespace OHOS {
namespace IotcManagement {

class IotCoapControlBuilder : public CoapInfoBuilder {
public:
    IotCoapControlBuilder(const std::string& server, int32_t port, const std::string& request,
        std::shared_ptr<SpekeMessageCryptor> decoder,
        const std::vector<std::pair<int32_t, std::string>>& options = {});

    std::string MakeRequest() override;

    std::shared_ptr<BaseEntityModel> MakeResponse(const std::string& stream) override;

private:
    static const std::string API_CONTROL_DEVICE;
    std::shared_ptr<SpekeMessageCryptor> decoder_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOT_COAP_CONTROL_BUILDER_H
