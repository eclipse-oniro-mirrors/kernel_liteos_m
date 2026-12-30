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

#include "iotc_x25519.h"
#include "iotc_log.h"
#include "mbedtls/ecdh.h"
#include "mbedtls/ecp.h"
#include "mbedtls/bignum.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
#include <cstring>
#include <mutex>

namespace OHOS {
namespace IotcManagement {

namespace {

constexpr uint32_t X25519_KEY_LEN = 32;
constexpr uint32_t X25519_COORDINATE_Z = 1;
constexpr uint32_t SIGN_MASK = 0x7F;

struct SharedRng {
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context ctrDrbg;
    std::mutex mu;
    bool ready;

    SharedRng() : ready(false)
    {
        mbedtls_entropy_init(&entropy);
        mbedtls_ctr_drbg_init(&ctrDrbg);
    }

    ~SharedRng()
    {
        mbedtls_ctr_drbg_free(&ctrDrbg);
        mbedtls_entropy_free(&entropy);
    }

    int32_t Ensure()
    {
        if (ready) {
            return 0;
        }
        std::lock_guard<std::mutex> lock(mu);
        if (ready) {
            return 0;
        }
        static const char kPersonal[] = "iotc_x25519";
        int ret = mbedtls_ctr_drbg_seed(&ctrDrbg, mbedtls_entropy_func, &entropy,
            reinterpret_cast<const unsigned char*>(kPersonal), sizeof(kPersonal) - 1);
        if (ret == 0) {
            ready = true;
        }
        return ret;
    }
};

SharedRng& GetSharedRng()
{
    static SharedRng rng;
    static const int32_t ok = rng.Ensure();
    (void)ok;
    return rng;
}

int SharedRngRandom(void* /*ctx*/, unsigned char* output, size_t outLen)
{
    if (output == nullptr || outLen == 0) {
        return -1;
    }
    SharedRng& rng = GetSharedRng();
    std::lock_guard<std::mutex> lock(rng.mu);
    if (!rng.ready) {
        return -1;
    }
    int ret = mbedtls_ctr_drbg_random(&rng.ctrDrbg, output, outLen);
    return (ret == 0) ? 0 : -1;
}

void SwapEndian(uint8_t* buf, uint32_t len)
{
    if (buf == nullptr || len == 0) {
        return;
    }
    for (uint32_t i = 0; i < len / 2; ++i) {
        uint8_t tmp = buf[i];
        buf[i] = buf[len - i - 1];
        buf[len - i - 1] = tmp;
    }
}

} // namespace

void IotcX25519::ClampPrivateKey(std::vector<uint8_t>& privateKey)
{
    if (privateKey.size() != X25519_KEY_LEN) {
        return;
    }
    privateKey[0] &= 248U;
    privateKey[31] &= 127U;
    privateKey[31] |= 64U;
}

void IotcX25519::SecureClear(std::vector<uint8_t>& data)
{
    if (!data.empty()) {
        std::memset(data.data(), 0, data.size());
    }
}

std::vector<uint8_t> IotcX25519::GeneratePrivateKey()
{
    std::vector<uint8_t> privateKey(X25519_KEY_LEN, 0);

    SharedRng& rng = GetSharedRng();
    std::lock_guard<std::mutex> lock(rng.mu);
    if (!rng.ready || mbedtls_ctr_drbg_random(&rng.ctrDrbg, privateKey.data(), X25519_KEY_LEN) != 0) {
        IOTC_LOGW("IotcX25519::GeneratePrivateKey ctr_drbg random failed");
        SecureClear(privateKey);
        return {};
    }

    ClampPrivateKey(privateKey);
    return privateKey;
}

/*
 * EC SPEKE 字节序约定：本函数对入参 peerPk/localSk 先 mask 高位、再 SwapEndian，
 * 最后 read_binary(BE) 写入 MPI，最终送入 mbedtls_ecdh_compute_shared。无论入参
 * 是 BE 字节（来自 HashToCurveX25519::HashToPoint）还是 LE 字节（来自线缆），均
 * 走同一条链路，两侧统一才能保证 X25519 DH 对称性，HMAC 校验才能通过。
 */
static std::vector<uint8_t> X25519Compute(const uint8_t* localSk, const uint8_t* peerPk)
{
    mbedtls_ecp_group grp;
    mbedtls_ecp_point peerPoint;
    mbedtls_mpi localD;
    mbedtls_mpi sharedZ;

    mbedtls_ecp_group_init(&grp);
    mbedtls_ecp_point_init(&peerPoint);
    mbedtls_mpi_init(&localD);
    mbedtls_mpi_init(&sharedZ);

    std::vector<uint8_t> output;

    int ret = mbedtls_ecp_group_load(&grp, MBEDTLS_ECP_DP_CURVE25519);
    if (ret != 0) {
        IOTC_LOGE("X25519Compute group_load failed [-0x%04x]", -ret);
        goto cleanup;
    }

    {
        uint8_t peerPkBe[X25519_KEY_LEN] = { 0 };
        uint8_t localSkBe[X25519_KEY_LEN] = { 0 };
        std::memcpy(peerPkBe, peerPk, X25519_KEY_LEN);
        peerPkBe[X25519_KEY_LEN - 1] &= SIGN_MASK;
        std::memcpy(localSkBe, localSk, X25519_KEY_LEN);
        localSkBe[X25519_KEY_LEN - 1] &= SIGN_MASK;

        SwapEndian(peerPkBe, X25519_KEY_LEN);
        SwapEndian(localSkBe, X25519_KEY_LEN);

        ret = mbedtls_mpi_read_binary(&peerPoint.MBEDTLS_PRIVATE(X), peerPkBe, X25519_KEY_LEN);
        if (ret == 0) {
            ret = mbedtls_mpi_lset(&peerPoint.MBEDTLS_PRIVATE(Z), X25519_COORDINATE_Z);
        }
        if (ret == 0) {
            ret = mbedtls_mpi_read_binary(&localD, localSkBe, X25519_KEY_LEN);
        }
        if (ret != 0) {
            IOTC_LOGE("X25519Compute prepare input failed [-0x%04x]", -ret);
            goto cleanup;
        }
    }

    if (GetSharedRng().ready == false) {
        IOTC_LOGE("X25519Compute ctr_drbg not ready");
        goto cleanup;
    }

    ret = mbedtls_ecdh_compute_shared(&grp, &sharedZ, &peerPoint, &localD,
        SharedRngRandom, nullptr);
    if (ret != 0) {
        IOTC_LOGE("X25519Compute ecdh_compute_shared failed [-0x%04x]", -ret);
        goto cleanup;
    }

    {
        output.resize(X25519_KEY_LEN, 0);
        ret = mbedtls_mpi_write_binary(&sharedZ, output.data(), output.size());
        if (ret != 0) {
            IOTC_LOGE("X25519Compute write_binary failed [-0x%04x]", -ret);
            output.clear();
            goto cleanup;
        }
        SwapEndian(output.data(), output.size());
    }

cleanup:
    mbedtls_ecp_group_free(&grp);
    mbedtls_ecp_point_free(&peerPoint);
    mbedtls_mpi_free(&localD);
    mbedtls_mpi_free(&sharedZ);
    return output;
}

std::vector<uint8_t> IotcX25519::ComputePublicKey(const std::vector<uint8_t>& privateKey)
{
    if (privateKey.size() != X25519_KEY_LEN) {
        return {};
    }

    // 按 X25519 规范，X25519(a, 9) 等价于 a 的公钥，公钥点的 X 坐标即为 X25519 输出。
    std::vector<uint8_t> clamped(privateKey);
    ClampPrivateKey(clamped);

    static const uint8_t basepoint[32] = {
        0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    };

    std::vector<uint8_t> pub = X25519Compute(clamped.data(), basepoint);
    SecureClear(clamped);
    return pub;
}

std::vector<uint8_t> IotcX25519::ComputeSharedSecret(const std::vector<uint8_t>& privateKey,
    const std::vector<uint8_t>& publicKey)
{
    if (privateKey.size() != X25519_KEY_LEN || publicKey.size() != X25519_KEY_LEN) {
        IOTC_LOGW("IotcX25519::ComputeSharedSecret invalid size priv=%{public}zu pub=%{public}zu",
            privateKey.size(), publicKey.size());
        return {};
    }

    std::vector<uint8_t> clamped(privateKey);
    ClampPrivateKey(clamped);

    std::vector<uint8_t> shared = X25519Compute(clamped.data(), publicKey.data());
    SecureClear(clamped);
    return shared;
}

} // namespace IotcManagement
} // namespace OHOS