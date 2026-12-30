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
 * 媒体通道的令牌：控制中枢向端侧设备取图、取语音、看实时画面时，用请求头
 * 带上一个令牌，设备与自己的计算结果比对，一致才放行。
 *
 * 令牌从配对凭据里的 authCode 派生。配对完成后控制中枢和设备各自保存着同一份凭据，
 * 所以两边能各自算出相同的令牌，不需要另外交换秘密。解除配对或者重新配对之后，
 * 凭据变了，令牌随之改变。
 *
 * 协议核心只负责「由 authCode 算出令牌」这一步。凭据由调用方保管（见
 * oneconnect_credential.h），按设备查出 authCode 是调用方的事。
 */

#ifndef ONECONNECT_MEDIA_TOKEN_H
#define ONECONNECT_MEDIA_TOKEN_H

#include <string>

namespace OHOS {
namespace IotcManagement {

/*
 * 由配对凭据里的 authCode 算出媒体通道的令牌：以 authCode 字符串的字节为密钥，对固定
 * 文字计算 HMAC-SHA256，结果写成小写的十六进制，共 64 个字符。
 * authCode 为空时返回空字符串。
 */
std::string DeriveMediaToken(const std::string& authCode);

} // namespace IotcManagement
} // namespace OHOS

#endif // ONECONNECT_MEDIA_TOKEN_H
