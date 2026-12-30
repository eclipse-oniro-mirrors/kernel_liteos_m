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

#include "speke_utils.h"
#include "iotc_log.h"
#include "iotc_mpi.h"
#include "iotc_kdf.h"
#include "iotc_x25519.h"
#include "global_params.h"
#include "x25519/hash_to_curve_x25519.h"
#include "iotc_constants.h"
#include <cstring>
#include <cstdint>
#include <vector>

namespace OHOS {
namespace IotcManagement {

const std::string SpekeUtils::MOD_POW_384 =
    "FFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD129024E088A67CC74"
    "020BBEA63B139B22514A08798E3404DDEF9519B3CD3A431B302B0A6DF25F1437"
    "4FE1356D6D51C245E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7ED"
    "EE386BFB5A899FA5AE9F24117C4B1FE649286651ECE45B3DC2007CB8A163BF05"
    "98DA48361C55D39A69163FA8FD24CF5F83655D23DCA3AD961C62F356208552BB"
    "9ED529077096966D670C354E4ABC9804F1746C08CA18217C32905E462E36CE3B"
    "E39E772C180E86039B2783A2EC07A28FB5C55DF06F4C52C9DE2BCBF695581718"
    "3995497CEA956AE515D2261898FA051015728E5A8AAAC42DAD33170D04507A33"
    "A85521ABDF1CBA64ECFB850458DBEF0A8AEA71575D060C7DB3970F85A6E1E4C7"
    "ABF5AE8CDB0933D71E8C94E04A25619DCEE3D2261AD2EE6BF12FFA06D98A0864"
    "D87602733EC86A64521F2B18177B200CBBE117577A615D6C770988C0BAD946E2"
    "08E24FA074E5AB3143DB5BFCE0FD108E4B82D120A93AD2CAFFFFFFFFFFFFFFFF";

const std::string SpekeUtils::MOD_POW_256 =
    "FFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD129024E088A67CC74"
    "020BBEA63B139B22514A08798E3404DDEF9519B3CD3A431B302B0A6DF25F1437"
    "4FE1356D6D51C245E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7ED"
    "EE386BFB5A899FA5AE9F24117C4B1FE649286651ECE45B3DC2007CB8A163BF05"
    "98DA48361C55D39A69163FA8FD24CF5F83655D23DCA3AD961C62F356208552BB"
    "9ED529077096966D670C354E4ABC9804F1746C08CA18217C32905E462E36CE3B"
    "E39E772C180E86039B2783A2EC07A28FB5C55DF06F4C52C9DE2BCBF695581718"
    "3995497CEA956AE515D2261898FA051015728E5A8AACAA68FFFFFFFFFFFFFFFF";

SpekeUtils::SpekeUtils()
    : pakeType_(SpekeType::SPEKE_384)
{
}

SpekeUtils::~SpekeUtils()
{
}

void SpekeUtils::SetSpekeType(SpekeType type)
{
    pakeType_ = type;
}

SpekeType SpekeUtils::GetSpekeType() const
{
    return pakeType_;
}

int32_t SpekeUtils::GetPrivateParamLen()
{
    if (pakeType_ == SpekeType::SPEKE_EC) {
        return static_cast<int32_t>(GlobalParams::PAKE_PUBLIC_BYTE_LEN_EC);
    }
    if (pakeType_ == SpekeType::SPEKE_256) {
        return GlobalParams::SPEKE_SECRET_LENGTH_256_MOD;
    }
    return GlobalParams::SPEKE_SECRET_LENGTH;
}

uint32_t SpekeUtils::GetDlPublicLength() const
{
    return (pakeType_ == SpekeType::SPEKE_256)
        ? GlobalParams::SPEKE_PUBLIC_LENGTH_256_MOD
        : GlobalParams::SPEKE_PUBLIC_LENGTH_384_MOD;
}

int32_t SpekeUtils::LoadModulus(IotcMpi& mpiN) const
{
    const std::string& nHex = (pakeType_ == SpekeType::SPEKE_384) ? MOD_POW_384 : MOD_POW_256;
    return mpiN.ReadString(GlobalParams::MPI_RADIX, nHex.c_str());
}

std::vector<uint8_t> SpekeUtils::FormatMpiToFixedLength(IotcMpi& mpiResult, uint32_t targetLen) const
{
    if (targetLen == 0) {
        IOTC_LOGE("FormatMpiToFixedLength target length is zero");
        return {};
    }

    std::vector<uint8_t> output(targetLen, 0);
    if (mpiResult.ExportBinary(output.data(), targetLen) != 0) {
        IOTC_LOGE("FormatMpiToFixedLength export mpi failed");
        return {};
    }
    return output;
}

std::vector<uint8_t> SpekeUtils::ComputeSharedBaseEc(const std::vector<uint8_t>& secret)
{
    if (secret.size() != GlobalParams::PAKE_SECRET_LENGTH_EC) {
        IOTC_LOGW("SpekeUtils::ComputeSharedBaseEc secret size=%{public}zu invalid",
            secret.size());
        return {};
    }
    /*
     * EC SPEKE：base.x 必须以 BE 字节返回，详见 HashToCurveX25519::HashToPoint
     * 与 MpiToBytes32Be 的注释；进入 IotcX25519::ComputeSharedSecret 后会经
     * "SwapEndian + read_binary(BE)" 链路，与 ComputeSharedKeyEc 接收 LE 线缆
     * 字节时在同一约定下，保证 X25519 DH 对称性。
     */
    return HashToCurveX25519::HashToPoint(secret);
}

std::vector<uint8_t> SpekeUtils::ComputeSharedBaseDl(const std::vector<uint8_t>& secret)
{
    IotcMpi mpiSecret;
    IotcMpi mpiExp;
    IotcMpi mpiN;
    IotcMpi mpiResult;

    if (mpiSecret.ImportBinary(secret.data(), secret.size()) != 0) {
        IOTC_LOGE("ComputeSharedBaseDl import secret failed");
        return {};
    }
    if (mpiExp.ReadString(GlobalParams::MPI_RADIX, "2") != 0) {
        IOTC_LOGE("ComputeSharedBaseDl read exp failed");
        return {};
    }
    if (LoadModulus(mpiN) != 0) {
        IOTC_LOGE("ComputeSharedBaseDl read modulus failed");
        return {};
    }
    if (mpiResult.Exp(&mpiSecret, &mpiExp, &mpiN) != 0) {
        IOTC_LOGE("ComputeSharedBaseDl exp failed");
        return {};
    }

    return FormatMpiToFixedLength(mpiResult, GetDlPublicLength());
}

std::vector<uint8_t> SpekeUtils::ComputeSharedBase(const std::vector<uint8_t>& secret)
{
    if (secret.empty()) {
        IOTC_LOGW("SpekeUtils::ComputeSharedBase secret is empty");
        return {};
    }
    if (pakeType_ == SpekeType::SPEKE_EC) {
        return ComputeSharedBaseEc(secret);
    }
    return ComputeSharedBaseDl(secret);
}

std::vector<uint8_t> SpekeUtils::ComputePublicParameterEc(const std::vector<uint8_t>& base,
    const std::vector<uint8_t>& privateParam)
{
    /*
     * EC SPEKE：base 是 HashToCurveX25519::HashToPoint 输出的 BE 字节，
     * privateParam 是 IotcX25519::GeneratePrivateKey 输出的 LE 字节。
     * 进入 IotcX25519::ComputeSharedSecret 后统一走 SwapEndian + read_binary(BE)
     * 链路：BE 输入得到 byte_reversed(数值) 的 MPI，LE 输入得到数值本身的 MPI。
     * 本路径与 ComputeSharedKeyEc 共用同一约定，X25519 DH 对称性才能成立。
     */
    return IotcX25519::ComputeSharedSecret(privateParam, base);
}

std::vector<uint8_t> SpekeUtils::ComputePublicParameterDl(const std::vector<uint8_t>& base,
    const std::vector<uint8_t>& privateParam)
{
    IotcMpi mpiBase;
    IotcMpi mpiExp;
    IotcMpi mpiN;
    IotcMpi mpiResult;

    if (mpiBase.ImportBinary(base.data(), base.size()) != 0) {
        IOTC_LOGE("ComputePublicParameterDl import base failed");
        return {};
    }
    if (mpiExp.ImportBinary(privateParam.data(), privateParam.size()) != 0) {
        IOTC_LOGE("ComputePublicParameterDl import exp failed");
        return {};
    }
    if (LoadModulus(mpiN) != 0) {
        IOTC_LOGE("ComputePublicParameterDl read modulus failed");
        return {};
    }
    if (mpiResult.Exp(&mpiBase, &mpiExp, &mpiN) != 0) {
        IOTC_LOGE("ComputePublicParameterDl mod exp failed");
        return {};
    }

    return FormatMpiToFixedLength(mpiResult, GetDlPublicLength());
}

std::vector<uint8_t> SpekeUtils::ComputePublicParameter(const std::vector<uint8_t>& base,
    const std::vector<uint8_t>& privateParam)
{
    if (base.empty() || privateParam.empty()) {
        IOTC_LOGW("SpekeUtils::ComputePublicParameter invalid param");
        return {};
    }
    if (pakeType_ == SpekeType::SPEKE_EC) {
        return ComputePublicParameterEc(base, privateParam);
    }
    return ComputePublicParameterDl(base, privateParam);
}

std::vector<uint8_t> SpekeUtils::ComputeSharedKeyEc(const std::vector<uint8_t>& selfPrivateParam,
    const std::vector<uint8_t>& peerPublicParam)
{
    /*
     * EC SPEKE：selfPrivateParam / peerPublicParam 都是 LE 字节（线缆格式）。
     * 进入 IotcX25519::ComputeSharedSecret 后经 SwapEndian 转 BE 字节再
     * read_binary(BE)，得到 MPI = 数值本身。与 ComputePublicParameterEc 走同
     * 一链路但语义对称，两侧一致即可保证 X25519 DH 对称性。
     */
    return IotcX25519::ComputeSharedSecret(selfPrivateParam, peerPublicParam);
}

std::vector<uint8_t> SpekeUtils::ComputeSharedKeyDl(const std::vector<uint8_t>& selfPrivateParam,
    const std::vector<uint8_t>& peerPublicParam)
{
    IotcMpi mpiBase;
    IotcMpi mpiExp;
    IotcMpi mpiN;
    IotcMpi mpiResult;

    if (mpiBase.ImportBinary(peerPublicParam.data(), peerPublicParam.size()) != 0) {
        IOTC_LOGE("ComputeSharedKeyDl import peer public param failed");
        return {};
    }
    if (mpiExp.ImportBinary(selfPrivateParam.data(), selfPrivateParam.size()) != 0) {
        IOTC_LOGE("ComputeSharedKeyDl import self private param failed");
        return {};
    }
    if (LoadModulus(mpiN) != 0) {
        IOTC_LOGE("ComputeSharedKeyDl read modulus failed");
        return {};
    }
    if (mpiResult.Exp(&mpiBase, &mpiExp, &mpiN) != 0) {
        IOTC_LOGE("ComputeSharedKeyDl mod exp failed");
        return {};
    }

    return FormatMpiToFixedLength(mpiResult, GetDlPublicLength());
}

std::vector<uint8_t> SpekeUtils::ComputeSharedKey(const std::vector<uint8_t>& selfPrivateParam,
    const std::vector<uint8_t>& peerPublicParam)
{
    if (selfPrivateParam.empty() || peerPublicParam.empty()) {
        IOTC_LOGW("ComputeSharedKey invalid param");
        return {};
    }
    if (pakeType_ == SpekeType::SPEKE_EC) {
        return ComputeSharedKeyEc(selfPrivateParam, peerPublicParam);
    }
    return ComputeSharedKeyDl(selfPrivateParam, peerPublicParam);
}

std::vector<uint8_t> SpekeUtils::DeriveBaseSecretV2(const std::vector<uint8_t>& pin,
    const std::vector<uint8_t>& salt, uint32_t iterations)
{
    if (pin.empty() || salt.empty() || iterations == 0) {
        IOTC_LOGW("SpekeUtils::DeriveBaseSecretV2 invalid param");
        return {};
    }
    if (pakeType_ != SpekeType::SPEKE_EC) {
        IOTC_LOGW("SpekeUtils::DeriveBaseSecretV2 only EC path supported");
        return {};
    }

    std::vector<uint8_t> finalSalt;
    uint32_t baseInfoLen = (uint32_t)strlen(CommonConstants::BASE_INFO_V2);
    finalSalt.reserve(salt.size() + baseInfoLen);
    finalSalt.insert(finalSalt.end(), salt.begin(), salt.end());
    finalSalt.insert(finalSalt.end(), CommonConstants::BASE_INFO_V2,
        CommonConstants::BASE_INFO_V2 + baseInfoLen);

    uint32_t keyLen = GlobalParams::PAKE_SECRET_LENGTH_EC;
    IotcPbkdf2HmacParam param {};
    param.md = IotcMdType::IOTC_MD_SHA512;
    param.password = pin.data();
    param.passwordLen = pin.size();
    param.salt = finalSalt.data();
    param.saltLen = finalSalt.size();
    param.iterCount = iterations;

    std::vector<uint8_t> derivedKey(keyLen, 0);
    int32_t ret = IotcKdf().Pkcs5Pbkdf2Hmac(&param, derivedKey.data(), keyLen);
    if (ret != 0) {
        IOTC_LOGE("SpekeUtils::DeriveBaseSecretV2 PBKDF2 failed, ret=%{public}d", ret);
        std::memset(derivedKey.data(), 0, derivedKey.size());
        std::memset(finalSalt.data(), 0, finalSalt.size());
        return {};
    }

    std::memset(finalSalt.data(), 0, finalSalt.size());
    return derivedKey;
}

std::vector<uint8_t> SpekeUtils::DeriveSessionKey(const std::vector<uint8_t>& sharedSecret,
    const std::vector<uint8_t>& salt, const std::vector<uint8_t>& info, uint32_t keyLen)
{
    if (sharedSecret.empty() || salt.empty() || info.empty() || keyLen == 0) {
        IOTC_LOGW("SpekeUtils::DeriveSessionKey invalid param");
        return {};
    }

    /* 仅 EC 路径使用 HKDF-SHA256 派生会话密钥；DL 路径由调用方继续走原 HKDF-SHA256 流程。 */
    if (pakeType_ != SpekeType::SPEKE_EC) {
        IOTC_LOGW("SpekeUtils::DeriveSessionKey only EC path supported here");
        return {};
    }

    IotcHkdfParam param {};
    param.md = IotcMdType::IOTC_MD_SHA256;
    param.material = sharedSecret.data();
    param.materialLen = sharedSecret.size();
    param.salt = salt.data();
    param.saltLen = salt.size();
    param.info = info.data();
    param.infoLen = info.size();

    std::vector<uint8_t> derivedKey(keyLen, 0);
    int32_t ret = IotcKdf().Hkdf(&param, derivedKey.data(), keyLen);
    if (ret != 0) {
        IOTC_LOGE("SpekeUtils::DeriveSessionKey HKDF failed, ret=%{public}d", ret);
        std::memset(derivedKey.data(), 0, derivedKey.size());
        return {};
    }

    return derivedKey;
}

} // namespace IotcManagement
} // namespace OHOS
