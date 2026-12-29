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

#include "iot_coap_config_builder.h"
#include "common_util.h"
#include "crypto_base64.h"
#include "iotc_log.h"
#include "iotc_coap_constant.h"

namespace OHOS {
namespace IotcManagement {

IotCoapConfigBuilder::IotCoapConfigBuilder(const std::string& server, int32_t port,
    const std::string& request, std::shared_ptr<SpekeMessageCryptor> decoder)
    : decoder_(decoder)
{
    server_ = server;
    port_ = port;
    uri_ = CoapCommon::API_CLOUD_SETUP_V2;
    request_ = request;
}

std::string IotCoapConfigBuilder::MakeRequest()
{
    if (decoder_ == nullptr) {
        IOTC_LOGW("IotCoapConfigBuilder::MakeRequest decoder is null");
        return "";
    }

    std::vector<uint8_t> uData = CommonUtil::StringToUint8Array(request_);
    if (uData.empty()) {
        IOTC_LOGW("IotCoapConfigBuilder::MakeRequest stringToUint8Array failed");
        return "";
    }

    std::vector<uint8_t> encryptData = decoder_->EncryptData(uData);
    if (encryptData.empty()) {
        IOTC_LOGW("IotCoapConfigBuilder::MakeRequest encryptData failed");
        return "";
    }

    return CryptoBase64::Encode(encryptData);
}

std::shared_ptr<BaseEntityModel> IotCoapConfigBuilder::MakeResponse(const std::string& stream)
{
    if (decoder_ == nullptr) {
        IOTC_LOGW("IotCoapConfigBuilder::MakeResponse decoder is null");
        return nullptr;
    }

    std::vector<uint8_t> decodedBytes = CryptoBase64::Decode(stream);
    if (decodedBytes.empty()) {
        IOTC_LOGW("IotCoapConfigBuilder::MakeResponse base64 decode failed");
        return nullptr;
    }

    std::vector<uint8_t> decryptData = decoder_->DecryptData(decodedBytes);
    if (decryptData.empty()) {
        IOTC_LOGW("IotCoapConfigBuilder::MakeResponse decryptData failed");
        return nullptr;
    }

    std::string response = CommonUtil::Uint8ArrayToString(decryptData);
    auto model = std::make_shared<BaseEntityModel>();
    model->responseData = response;
    return model;
}

} // namespace IotcManagement
} // namespace OHOS
