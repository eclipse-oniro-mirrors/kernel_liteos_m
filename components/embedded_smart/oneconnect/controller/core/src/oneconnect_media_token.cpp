/*
 * Copyright (c) 2026 OneConnect Project Contributors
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

/*
 * 媒体通道令牌的派生实现（接口说明见 oneconnect_media_token.h）。
 */

#include "oneconnect_media_token.h"

#include <cstdio>
#include <vector>

#include "crypto_kdf.h"

namespace OHOS {
namespace IotcManagement {
namespace {

/* 两个实现都认的固定文字。它让媒体通道的令牌不同于用同一份 authCode 为控制通道
 * 派生出的会话密钥。 */
constexpr char MEDIA_TOKEN_LABEL[] = "oneconnect-media-token-v1";

std::vector<uint8_t> BytesOf(const std::string& text)
{
    return std::vector<uint8_t>(text.begin(), text.end());
}
} // namespace

std::string DeriveMediaToken(const std::string& authCode)
{
    /* 没有配对凭据就没有令牌。应用靠空的结果认出这种情况，不去取图，所以在这里直接返回，
     * 不依赖下面的计算函数对空密钥的处理。 */
    if (authCode.empty()) {
        return std::string();
    }
    const std::vector<uint8_t> mac = CryptoKdf::HmacSha256(BytesOf(authCode), BytesOf(MEDIA_TOKEN_LABEL));
    /* 协议核心的十六进制工具写的是大写，而约定要求小写，所以在这里自己转 */
    static const char digits[] = "0123456789abcdef";
    std::string token;
    token.reserve(mac.size() * 2);
    for (uint8_t byte : mac) {
        token.push_back(digits[byte >> 4]);
        token.push_back(digits[byte & 0x0F]);
    }
    return token;
}

} // namespace IotcManagement
} // namespace OHOS
