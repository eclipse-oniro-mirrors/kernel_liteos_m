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

#include "session_structure.h"
#include "common_util.h"
#include "crypto_base64.h"
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {

constexpr const char* ACK_STRING_VALUE = "{\"errcode\":0}";

SessionStructure::SessionStructure(std::shared_ptr<SpekeMessageCryptor> decoder, std::shared_ptr<IotCoapSessionEntity> coapSession)
    : decoder_(decoder), coapSession_(coapSession)
{
    if (!decoder_) {
        IOTC_LOGW("SessionStructure::SessionStructure decoder is null");
        return;
    }

    std::vector<uint8_t> ackBytes = CommonUtil::StringToUint8Array(ACK_STRING_VALUE);
    if (ackBytes.empty()) {
        IOTC_LOGW("SessionStructure::SessionStructure ackBytes is empty");
        return;
    }

    std::vector<uint8_t> encryptedBytes = decoder_->EncryptData(ackBytes);
    if (encryptedBytes.empty()) {
        IOTC_LOGW("SessionStructure::SessionStructure encryptedBytes is empty");
        return;
    }

    responseData_ = CryptoBase64::Encode(encryptedBytes);
    if (responseData_.empty()) {
        IOTC_LOGW("SessionStructure::SessionStructure base64 encode failed");
        return;
    }
}

SessionStructure::~SessionStructure()
{
}

} // namespace IotcManagement
} // namespace OHOS
