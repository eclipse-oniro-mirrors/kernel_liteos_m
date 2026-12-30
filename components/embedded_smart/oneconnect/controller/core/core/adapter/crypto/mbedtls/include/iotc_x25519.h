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

#ifndef IOTC_X25519_H
#define IOTC_X25519_H

#include <cstdint>
#include <vector>

namespace OHOS {
namespace IotcManagement {

/**
 * @brief X25519 (RFC 7748) 适配，基于 mbedtls ECP/Curve25519。
 *
 * 提供 EC SPEKE 所需的私钥生成与共享密钥派生。
 * 输入输出均为 32B 原始字节序列（不含 DER/ASN.1 元数据），按 X25519 线序
 * 统一为 little-endian；私钥在生成后会按 RFC 7748 §5 做 clamp 处理。
 */
class IotcX25519 {
public:
    /**
     * @brief 生成符合 RFC 7748 的 32B X25519 私钥。
     * @return 32B 私钥，失败返回空 vector。
     */
    static std::vector<uint8_t> GeneratePrivateKey();

    /**
     * @brief 计算 X25519(priv, peer) 的共享密钥。
     * @param privateKey 32B 私钥（已 clamp 或未 clamp 均可，内部强制 clamp）。
     * @param publicKey  32B 对端公钥或 base 点。
     * @return 32B sharedSecret，失败返回空 vector。
     */
    static std::vector<uint8_t> ComputeSharedSecret(const std::vector<uint8_t>& privateKey,
        const std::vector<uint8_t>& publicKey);

    /**
     * @brief 由 32B 私钥派生对应的 32B X25519 公钥。
     * @param privateKey 32B 私钥。
     * @return 32B 公钥，失败返回空 vector。
     */
    static std::vector<uint8_t> ComputePublicKey(const std::vector<uint8_t>& privateKey);

    /**
     * @brief 对 32B 私钥按 RFC 7748 §5 做 clamp。
     * @param privateKey 32B 输入，将被原地修改。
     */
    static void ClampPrivateKey(std::vector<uint8_t>& privateKey);

    /**
     * @brief 抹除 vector 中的敏感字节（置 0）。
     */
    static void SecureClear(std::vector<uint8_t>& data);

private:
    static constexpr uint32_t X25519_KEY_LEN = 32;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_X25519_H