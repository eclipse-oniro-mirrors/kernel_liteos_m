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

#ifndef HASH_TO_CURVE_X25519_H
#define HASH_TO_CURVE_X25519_H

#include <cstdint>
#include <vector>

namespace OHOS {
namespace IotcManagement {

/**
 * @brief 将 96B 的 HKDF 派生 secret 哈希到 Curve25519 上的合法 x 坐标。
 *
 * 实现参考 RFC 9380 §6.7.1 (Elligator 2 Method for Montgomery Curves)。
 *
 * 字节序约定: 本接口必须输出 BE 字节 (来自 mbedtls_mpi_write_binary，未做翻转)，
 * 否则会破坏 EC SPEKE 协商中 X25519 的 DH 对称性，导致 HMAC 校验失败。
 */
class HashToCurveX25519 {
public:
    /**
     * @brief 将 secret 哈希为 Curve25519 上的点 x 坐标。
     * @param secret PAKE_SECRET_LENGTH_EC (96) 字节输入。
     * @return 32B BE 字节；失败返回空 vector。
     */
    static std::vector<uint8_t> HashToPoint(const std::vector<uint8_t>& secret);
};

} // namespace IotcManagement
} // namespace OHOS

#endif // HASH_TO_CURVE_X25519_H