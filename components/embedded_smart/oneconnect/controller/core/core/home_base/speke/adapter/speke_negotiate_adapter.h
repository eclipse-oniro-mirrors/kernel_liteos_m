/*
 * Copyright (c) 2025-2025 Huawei Device Co., Ltd.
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

#ifndef SPEKE_NEGOTIATE_ADAPTER_H
#define SPEKE_NEGOTIATE_ADAPTER_H

#include <string>
#include <memory>
#include <vector>
#include <cstdint>
#include <atomic>
#include <mutex>
#include "iotc_constants.h"
#include "speke_callback.h"
#include "speke_transfer_layer.h"
#include "speke_request.h"
#include "speke_entity.h"
#include "speke_negotiate_callback.h"
#include "security_cipher.h"

namespace OHOS {
namespace IotcManagement {

class SpekeNegotiateAdapter : public std::enable_shared_from_this<SpekeNegotiateAdapter> {
public:
    /**
     * speke协商构造函数
     *
     * @param transferLayer 传输层(coap或者蓝牙)
     * @param protocolType speke协商协议类型
     */
    SpekeNegotiateAdapter(std::shared_ptr<SpekeTransferLayer> transferLayer, int32_t protocolType);

    ~SpekeNegotiateAdapter();

    /**
     * 开始speke协商
     *
     * @param spekeRequest 协商请求参数
     * @param callback speke协商回调
     */
    void StartSpekeNegotiate(std::shared_ptr<SpekeRequest> spekeRequest,
        std::shared_ptr<ResultCallback> callback);

    /**
     * 停止speke协商
     */
    void StopSpekeNegotiate();

    /**
     * 加密接口：明文 → 密文。
     */
    std::vector<uint8_t> EncryptData(const std::vector<uint8_t>& data);

    /**
     * 解密接口：密文 → 明文。
     */
    std::vector<uint8_t> DecryptData(const std::vector<uint8_t>& data);

    /**
     * 获取当前speke SessionId
     *
     * @return 当前 speke SessionId
     */
    std::string GetSessionId() const;

private:
    void StartBindDevice();

    void TransferLayerSend(const std::string& requestBody);

    void ProcessReceivedSpekeMsg(const std::string& response);

    void ProcessTransferFailure(int32_t errorCode);

    std::string StartNegotiateSpeke(int32_t spekeType, const std::string& pinCode,
        const std::string& deviceId, std::shared_ptr<SpekeNegotiateCallback> negotiateCallback,
        uint32_t protocolVersion);

    std::string mSessionId_;
    std::string mDevicePin_;
    std::string mDeviceId_;
    std::shared_ptr<SpekeTransferLayer> mTransferLayer_;
    std::shared_ptr<ResultCallback> mResultCallback_;
    std::shared_ptr<SecurityCipher> securityCipher_;
    int32_t mProtocolType_;
    uint32_t mProtocolVersion_;
    std::atomic<bool> terminalNotified_ {false};
    std::atomic<bool> cancelPending_ {false};
    std::atomic<bool> stopped_ {false};
    mutable std::mutex stateMutex_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SPEKE_NEGOTIATE_ADAPTER_H
