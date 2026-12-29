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

#ifndef E2E_SECURITY_API_H
#define E2E_SECURITY_API_H

#include <string>
#include <vector>
#include <cstdint>
#include <memory>
#include "iotc_constants.h"
#include "speke_negotiate_callback.h"
#include "security_cipher.h"

namespace OHOS {
namespace IotcManagement {

class E2eSecurityApi {
public:
    /**
     * SPEKE类型：HiChain
     */
    static constexpr int32_t SPEKE_TYPE_HICHAIN = 1;
    /**
     * SPEKE类型：安全组件
     */
    static constexpr int32_t SPEKE_TYPE_SECURITY = 0;

    /**
     * 业务需要在外部自行调用E2eSecurityApi::InitSecuritySdk()初始化安全组件
     */
    static void InitSecuritySdk();

    /**
     * 初始化端到端安全组件
     *
     * @param userId 用户Id
     * @param phoneAccountId 手机和账号Id
     * @param transportCount speke协商请求传输次数
     * @param transportInterval speke协商请求间隔
     */
    static void Init(const std::string& userId, const std::string& phoneAccountId,
        uint32_t transportCount = SPEKE_REQUEST_RETRANSPORT_COUNT,
        uint32_t transportInterval = SPEKE_REQUEST_RETRANSPORT_INTERVAL);

    /**
     * APP退出时调用，清除内存数据
     */
    static void Clear();

    /**
     * 退出账号时调用,销毁安全组件
     */
    static void Destroy();

    /**
     * 启动speke协商函数
     *
     * @param pinCode 设备PIN码
     * @param deviceId 云分配的设备id
     * @param negotiateCallback speke协商回调函数
     * @param spekeType speke类型,默认安全组件
     * @return speke协商的sessionId
     */
    static std::string StartNegotiateSpeke(const std::string& pinCode, const std::string& deviceId,
        std::shared_ptr<SpekeNegotiateCallback> negotiateCallback, int32_t spekeType = SPEKE_TYPE_SECURITY,
        uint32_t protocolVersion = CommonConstants::PROTOCOL_VERSION_V1);

    /**
     * 取消speke协商
     *
     * @param sessionId speke协商会话id
     * @param spekeType speke类型,默认安全组件
     * @return 取消speke协商结果
     */
    static bool CancelNegotiateSpeke(const std::string& sessionId, int32_t spekeType = SPEKE_TYPE_SECURITY);

    /**
     * 处理speke响应消息
     *
     * @param deviceId 云分配的设备id
     * @param jsonObject 响应消息
     * @param spekeType speke类型,默认安全组件
     */
    static void ProcessReceivedSpekeMsg(const std::string& deviceId, const std::string& response,
        int32_t spekeType = SPEKE_TYPE_SECURITY,
        uint32_t protocolVersion = CommonConstants::PROTOCOL_VERSION_V1);

    /**
     * 判断是否支持hiChain 3.0
     * @param version 设备版本号
     * @returns true:支持 false:不支持
     */
    static bool IsSupportHiChain(int32_t version);

    /**
     * 清除掉speke信息
     *
     * @param securityCipher speke加解密对象
     */
    static void DestorySpeke(std::shared_ptr<SecurityCipher> securityCipher);

    /**
     * 加密函数
     *
     * @param securityCipher speke加密对象
     * @param data 待加密数据
     * @return 加密后数据
     */
    static std::vector<uint8_t> EncryptData(std::shared_ptr<SecurityCipher> securityCipher, const std::vector<uint8_t>& data);

    /**
     * 解密函数
     *
     * @param securityCipher speke解密对象
     * @param data 待解密数据
     * @return 解密后数据
     */
    static std::vector<uint8_t> DecryptData(std::shared_ptr<SecurityCipher> securityCipher, const std::vector<uint8_t>& data);

private:
    static constexpr uint32_t SPEKE_REQUEST_RETRANSPORT_COUNT = 5;
    static constexpr uint32_t SPEKE_REQUEST_RETRANSPORT_INTERVAL = 1500;
    static constexpr const char* DEFAULT_SPEKE_USER_ID = "iotc_local_user";
};

} // namespace IotcManagement
} // namespace OHOS

#endif // E2E_SECURITY_API_H