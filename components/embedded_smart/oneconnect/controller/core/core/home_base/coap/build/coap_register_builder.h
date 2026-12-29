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

#ifndef COAP_REGISTER_BUILDER_H
#define COAP_REGISTER_BUILDER_H

#include "base_builder.h"

namespace OHOS {
namespace IotcManagement {

class CoapRegisterBuilder : public CoapInfoBuilder {
public:
    CoapRegisterBuilder(const std::string& server, int32_t port, const std::string& request);
    ~CoapRegisterBuilder() = default;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // COAP_REGISTER_BUILDER_H