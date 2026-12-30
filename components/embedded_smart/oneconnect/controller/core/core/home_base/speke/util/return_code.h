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

#ifndef RETURN_CODE_H
#define RETURN_CODE_H

namespace OHOS {
namespace IotcManagement {

class ReturnCode {
public:
    /** 操作成功 */
    static constexpr int32_t SUCCESS = 0x00000000;

    /** 操作失败 */
    static constexpr int32_t FAILED = 0x00000001;

    /** 请求冲突，存在相同会话ID的正在进行中的请求 */
    static constexpr int32_t CONFLICT_REQUEST = 0x80000001;

    /** 请求已取消 */
    static constexpr int32_t CANCELED = 0x80000002;

    /** 请求不存在或已结束 */
    static constexpr int32_t REQUEST_NOT_FOUND = 0x80000003;

    /** 请求被拒绝 */
    static constexpr int32_t REQUEST_REJECTED = 0x80000005;

    /** 请求已被接受 */
    static constexpr int32_t REQUEST_ACCEPTED = 0x80000006;

    /** PIN码错误 */
    static constexpr int32_t PIN_ERROR = 0x0F000011;

    /** PIN码错误已达最大次数，已锁定 */
    static constexpr int32_t PIN_ERROR_LOCK = 0x00004006;

    /** 未知错误 */
    static constexpr int32_t UNKNOWN = 0xF0000000;

    /** 参数无效 */
    static constexpr int32_t INVALID_PARAMETERS = 0xF0000001;

    /** 操作超时 */
    static constexpr int32_t TIMEOUT = 0xF0000003;

    /** 连接中断 */
    static constexpr int32_t CONNECTION_INTERRUPTED = 0xF0000009;

    /** 不支持的协议版本 */
    static constexpr int32_t UNSUPPORTED_VERSION = 0xF000000A;

    /** 载荷格式错误 */
    static constexpr int32_t BAD_PAYLOAD = 0xF000000B;

    /** 不支持的算法 */
    static constexpr int32_t ALGORITHM_UNSUPPORTED = 0xF000000C;

    /** 对端未知 */
    static constexpr int32_t PEER_UNKNOWN = 0xFF000000;

    /** 对端参数无效 */
    static constexpr int32_t PEER_INVALID_PARAMETERS = 0xFF000001;

    /** 对端超时 */
    static constexpr int32_t PEER_TIMEOUT = 0xFF000003;

    /** 对端载荷错误 */
    static constexpr int32_t PEER_BAD_PAYLOAD = 0xFF00000B;

    /** 对端不支持该算法 */
    static constexpr int32_t PEER_ALGORITHM_UNSUPPORTED = 0xFF00000C;

    /** 未初始化 */
    static constexpr int32_t NOT_INIT = 0xFFFFFFFF;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // RETURN_CODE_H