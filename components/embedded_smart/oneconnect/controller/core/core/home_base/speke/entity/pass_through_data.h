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

#ifndef PASS_THROUGH_DATA_H
#define PASS_THROUGH_DATA_H

#include <string>
#include <vector>
#include <memory>
#include "iotc_json_object.h"
#include "identity_info.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

class PassThroughData {
public:
    // 外部唯一可用构造函数
    PassThroughData(const std::string& securityJson, const std::string& sessionId,
        uint32_t protocolVersion = CommonConstants::PROTOCOL_VERSION_V1);

    std::string GetSessionId() const;
    /**
     * @brief 将透传数据转换为 JSON 字符串。
     * @param protocolVersion 广播协议版本号：PROTOCOL_VERSION_V1 (V1嵌套) 或 PROTOCOL_VERSION_V2 (扁平 spekeMsg1~4)。
     *                       0 时使用构造时的协议版本。
     */
    std::string ToJson(uint32_t protocolVersion = 0) const;
    std::string GetSecurityDataObject() const;
    int32_t GetOperationType() const;

    PassThroughData(const PassThroughData&) = delete;
    PassThroughData& operator=(const PassThroughData&) = delete;
    PassThroughData(PassThroughData&&) = delete;
    PassThroughData& operator=(PassThroughData&&) = delete;

    ~PassThroughData();

private:
    PassThroughData() = default;
    /**
     * @brief V1 协议：嵌套 securityData 格式输出。
     */
    std::string ToJsonV1() const;
    /**
     * @brief V2 协议：根据 payload.message 选择 spekeMsg1~4 输出。
     */
    std::string ToJsonV2() const;

    IotcJsonObject securityData_;
    std::string    phoneUuid_;
    std::vector<uint8_t> authIdBytes_;
    std::string    sessionId_;
    uint32_t    protocolVersion_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // PASS_THROUGH_DATA_H