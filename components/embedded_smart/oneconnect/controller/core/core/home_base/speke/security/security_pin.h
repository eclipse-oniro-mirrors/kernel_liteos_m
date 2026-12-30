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

#ifndef SECURITY_PIN_H
#define SECURITY_PIN_H

#include <string>
#include <cstdint>
#include <memory>
#include "iotc_constants.h"
#include "identity_info.h"
#include "message_config.h"
#include "speke_negotiate_callback.h"
#include "iotc_json_object.h"

namespace OHOS {
namespace IotcManagement {

class SecurityPin {
public:
    static constexpr int32_t SPEKE_TYPE_SECURITY = 0;
    static constexpr int32_t SPEKE_TYPE_HICHAIN = 1;

    /**
     * 初始化方法
     *
     * @param localIdentityInfo 用户信息
     * @param messageConfig 消息发送参数配置
     */
    static bool Init(std::shared_ptr<IdentityInfo> localIdentityInfo,
        std::shared_ptr<MessageConfig> messageConfig);

    /**
     * speke协商
     *
     * @param pinCode PIN码
     * @param deviceId 对端设备ID
     * @param spekeType speke类型
     * @param callback 回调方法
     * @return sessionId 会话ID，用于协商过程中断
     */
static std::string NegotiateSpeke(const std::string& pinCode, const std::string& deviceId,
        int32_t spekeType, std::shared_ptr<SpekeNegotiateCallback> callback,
        uint32_t protocolVersion = CommonConstants::PROTOCOL_VERSION_V1);

    /**
     * 透传消息接口
     *
     * @param message 对端消息内容
     * @param peerInfo 对端身份信息
     * @parsm spekeType speke类型
     */
    static void ReceivedMsg(const std::string& message, IdentityInfo* peerInfo, int32_t spekeType,
        uint32_t protocolVersion = CommonConstants::PROTOCOL_VERSION_V1);

    /**
     * 取消操作
     *
     * @param sessionId 会话Id
     * @param spekeType speke类型
     * @return 取消结果
     */
    static bool CancelRequest(const std::string& sessionId, int32_t spekeType);

    /**
     * 退出App时清理内存
     */
    static void CleanMemory();

    /**
     * 用于退出注销账号
     */
    static void Destroy();
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SECURITY_PIN_H