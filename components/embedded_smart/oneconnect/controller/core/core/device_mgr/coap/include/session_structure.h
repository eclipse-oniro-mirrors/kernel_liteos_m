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

#ifndef SESSION_STRUCTURE_H
#define SESSION_STRUCTURE_H

#include <string>
#include <memory>
#include "speke_message_cryptor.h"
#include "iot_coap_session_entity.h"

namespace OHOS {
namespace IotcManagement {

class SessionStructure {
public:
    SessionStructure(std::shared_ptr<SpekeMessageCryptor> decoder, std::shared_ptr<IotCoapSessionEntity> coapSession);
    ~SessionStructure();

public:
    std::shared_ptr<SpekeMessageCryptor> decoder_;
    std::shared_ptr<IotCoapSessionEntity> coapSession_;
    std::string responseData_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SESSION_STRUCTURE_H
