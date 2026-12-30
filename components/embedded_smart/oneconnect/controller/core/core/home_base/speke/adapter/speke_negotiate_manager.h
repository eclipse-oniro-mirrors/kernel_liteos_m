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

#ifndef SPEKE_NEGOTIATE_MANAGER_H
#define SPEKE_NEGOTIATE_MANAGER_H

#include <string>
#include <memory>
#include <mutex>
#include <vector>
#include <cstdint>
#include "speke_negotiate_adapter.h"
#include "speke_callback.h"
#include "speke_request.h"
#include "speke_entity.h"
#include "speke_message_cryptor.h"

namespace OHOS {
namespace IotcManagement {

class AdvBleRequest;

class SpekeNegotiateManager : public SpekeMessageCryptor {
public:
    SpekeNegotiateManager();

    ~SpekeNegotiateManager() = default;

    /**
     * 开始协商
     *
     * @param spekeRequest 协商请求参数
     * @param callback 协商回调, speke 成功或失败时调用
     * @param request 增强蓝牙请求数据(可选)
     */
    void Start(std::shared_ptr<SpekeRequest> spekeRequest, std::shared_ptr<ResultCallback> callback,
        std::shared_ptr<AdvBleRequest> request = nullptr);

    /**
     * 获取当前 speke SessionId
     *
     * @return 当前 speke SessionId
     */
    std::string GetSessionId() const;

    /**
     * 停止协商
     */
    void Clear() override;

    /**
     * 加密接口
     *
     * @param data 待加密数据
     * @return 加密后的数据
     */
    std::vector<uint8_t> DecryptData(const std::vector<uint8_t>& data) override;

    /**
     * 解密接口
     *
     * @param data 待解密的数据
     * @return 解密后的数据
     */
    std::vector<uint8_t> EncryptData(const std::vector<uint8_t>& data) override;

private:
    std::shared_ptr<SpekeNegotiateAdapter> mSpekeNegotiate_;
    mutable std::mutex mutex_;
    uint64_t generation_ = 0;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SPEKE_NEGOTIATE_MANAGER_H
