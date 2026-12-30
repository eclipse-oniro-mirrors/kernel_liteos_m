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

#ifndef SSPEKE_UTILS_H
#define SSPEKE_UTILS_H

#include <vector>
#include <cstdint>
#include <string>
#include "speke_type.h"

namespace OHOS {
namespace IotcManagement {

class IotcMpi;

class SpekeUtils {
public:
    SpekeUtils();

    ~SpekeUtils();

    void SetSpekeType(SpekeType type);

    int32_t GetPrivateParamLen();

    /**
     * @brief 计算共享基值
     * @param secret 密钥派生后的秘密值
     * @return 共享基值向量
     */
    std::vector<uint8_t> ComputeSharedBase(const std::vector<uint8_t>& secret);

    /**
     * @brief 计算公钥参数
     * @param base 共享基值
     * @param privateParam 私钥参数
     * @return 公钥参数向量(基值与私钥参数拼接)
     */
    std::vector<uint8_t> ComputePublicParameter(const std::vector<uint8_t>& base,
        const std::vector<uint8_t>& privateParam);

    /**
     * @brief 计算共享密钥
     * @param privateParam 自身的私钥参数
     * @param peerPublicParam 对端的公钥参数
     * @return 共享密钥(私钥参数与对端公钥参数拼接)
     */
    std::vector<uint8_t> ComputeSharedKey(const std::vector<uint8_t>& privateParam,
        const std::vector<uint8_t>& peerPublicParam);

    /**
     * @brief 获取当前 SPEKE 类型。
     */
    SpekeType GetSpekeType() const;

    /**
     * @brief EC SPEKE 路径使用 PBKDF2-HMAC-SHA512 从 PIN 派生初始 secret。
     */
    std::vector<uint8_t> DeriveBaseSecretV2(const std::vector<uint8_t>& pin,
        const std::vector<uint8_t>& salt, uint32_t iterations);

    /**
     * @brief EC SPEKE 路径下使用 HKDF-SHA256 派生会话密钥。
     *        DL SPEKE 路径下不调用，保持原 HKDF 流程。
     */
    std::vector<uint8_t> DeriveSessionKey(const std::vector<uint8_t>& sharedSecret,
        const std::vector<uint8_t>& salt, const std::vector<uint8_t>& info,
        uint32_t keyLen);

private:
    SpekeType pakeType_;

    static const std::string MOD_POW_384;
    static const std::string MOD_POW_256;

    /* DL SPEKE 私有方法 (模幂 base^pw mod N) */
    std::vector<uint8_t> ComputeSharedBaseDl(const std::vector<uint8_t>& secret);
    std::vector<uint8_t> ComputePublicParameterDl(const std::vector<uint8_t>& base,
        const std::vector<uint8_t>& privateParam);
    std::vector<uint8_t> ComputeSharedKeyDl(const std::vector<uint8_t>& selfPrivateParam,
        const std::vector<uint8_t>& peerPublicParam);

    /* EC SPEKE 私有方法 (X25519 + Elligator2) */
    std::vector<uint8_t> ComputeSharedBaseEc(const std::vector<uint8_t>& secret);
    std::vector<uint8_t> ComputePublicParameterEc(const std::vector<uint8_t>& base,
        const std::vector<uint8_t>& privateParam);
    std::vector<uint8_t> ComputeSharedKeyEc(const std::vector<uint8_t>& selfPrivateParam,
        const std::vector<uint8_t>& peerPublicParam);

    /* DL SPEKE 公共辅助 */
    uint32_t GetDlPublicLength() const;
    int32_t LoadModulus(IotcMpi& mpiN) const;
    std::vector<uint8_t> FormatMpiToFixedLength(IotcMpi& mpiResult, uint32_t targetLen) const;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SSPEKE_UTILS_H