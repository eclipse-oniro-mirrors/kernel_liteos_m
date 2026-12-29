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

#include "security_session_manager.h"
#include "iotc_log.h"
#include "crypto_kdf.h"
#include "crypto_random.h"
#include "e2e_security_api.h"
#include "iotc_constants.h"
#include "common_util.h"
#include "aes_gcm_util.h"

namespace OHOS {
namespace IotcManagement {

SecuritySessionManager::SecuritySessionManager(std::shared_ptr<CoapSessionEntity> entity, SecurityType type,
    uint32_t sessionLen)
    : mType_(type)
    , mIvLenGcm_(12)
    , mSessionLen_(sessionLen == 0 ? DEFAULT_SESSION_LEN : sessionLen)
{
    mSessionId_.resize(mSessionLen_, 0);
    mEntity_ = entity;
    mPskKey_.resize(DIGEST_LEN / 2, 0);
    mHmacDigest_.resize(DIGEST_LEN, 0);
}

bool SecuritySessionManager::Init()
{
    if (!mEntity_) {
        IOTC_LOGE("SecuritySessionManager::Init entity is null");
        return false;
    }

    if (E2eSecurityApi::IsSupportHiChain(mEntity_->GetDeviceVersion())) {
        return GetKeyByHiChain(mEntity_);
    }
    return GenerateKeyByAuthCode(mEntity_);
}

std::vector<uint8_t> SecuritySessionManager::Hmac(const std::vector<uint8_t>& data)
{
    if (mHmacDigest_.empty()) {
        IOTC_LOGW("SecuritySessionManager::Hmac digest is null!");
        return {};
    }

    auto mac = CryptoKdf::HmacSha256(mHmacDigest_, data);
    if (mac.empty()) {
        IOTC_LOGW("SecuritySessionManager::Hmac mac is null!");
        return {};
    }
    return mac;
}

bool SecuritySessionManager::GenerateKeyByAuthCode(std::shared_ptr<CoapSessionEntity> entity)
{
    if (entity == nullptr) {
        IOTC_LOGW("SecuritySessionManager::GenerateKeyByAuthCode entity is null");
        return false;
    }

    std::string authCode = entity->GetAuthCode();
    if (authCode.empty()) {
        IOTC_LOGW("SecuritySessionManager::GenerateKeyByAuthCode authCode is empty!");
        return false;
    }

    if (mType_ == SecurityType::TYPE_GCM && !entity->GetSessionId().empty() &&
        entity->GetSessionId().length() == mSessionLen_ * 2) {
        IOTC_LOGI("SecuritySessionManager::GenerateKeyByAuthCode init security SessionId.");
        auto tempSessionId = CommonUtil::ToBytesFromHex(entity->GetSessionId());
        if (tempSessionId.size() >= mSessionLen_) {
            for (size_t i = 0; i < mSessionLen_; ++i) {
                mSessionId_[i] = tempSessionId[i];
            }
        }
    }

    auto salt = GenerateSalt(entity);
    if (salt.empty()) {
        IOTC_LOGW("SecuritySessionManager::GenerateKeyByAuthCode salt is null!");
        return false;
    }

    auto pwd = CommonUtil::ToBytesFromHex(authCode);
    if (pwd.empty()) {
        IOTC_LOGW("SecuritySessionManager::GenerateKeyByAuthCode pwd is null!");
        return false;
    }

    auto digests = CryptoKdf::Pbkdf2HmacSha256(pwd, salt, COAP_SECURITY_DERIVE_ITERATOR_COUNT,
        CBC_SECURITY_DERIVE_KEY);
    for (auto& b : pwd) {
        b = 0;
    }
    pwd.clear();

    if (digests.size() != DIGEST_LEN) {
        IOTC_LOGW("SecuritySessionManager::GenerateKeyByAuthCode get digest error!");
        return false;
    }

    for (size_t i = 0; i < mPskKey_.size(); ++i) {
        mPskKey_[i] = digests[i];
    }

    mHmacDigest_ = CryptoKdf::Pbkdf2HmacSha256(mPskKey_, salt, COAP_SECURITY_DERIVE_ITERATOR_COUNT,
        CBC_SECURITY_DERIVE_KEY);
    if (mHmacDigest_.empty()) {
        IOTC_LOGW("SecuritySessionManager::GenerateKeyByAuthCode hmac digest is null!");
        return false;
    }

    IOTC_LOGI("SecuritySessionManager::GenerateKeyByAuthCode success");
    return true;
}

std::vector<uint8_t> SecuritySessionManager::GenerateSalt(std::shared_ptr<CoapSessionEntity> entity)
{
    std::vector<uint8_t> salt;
    if (entity == nullptr) {
        IOTC_LOGW("SecuritySessionManager::GenerateSalt entity is null");
        return salt;
    }

    std::string sn1 = entity->GetRandomNumberOne();
    std::string sn2 = entity->GetRandomNumberTwo();

    if (sn1.empty() || sn1.length() != SN_LEN || sn2.empty() || sn2.length() != SN_LEN) {
        IOTC_LOGW("SecuritySessionManager::GenerateSalt sn1 or sn2 is not right!");
        return salt;
    }

    auto bytesSn1 = CommonUtil::ToBytesFromHex(sn1);
    auto bytesSn2 = CommonUtil::ToBytesFromHex(sn2);

    if (bytesSn1.empty() || bytesSn2.empty()) {
        IOTC_LOGW("SecuritySessionManager::GenerateSalt bytesSn1 or bytesSn2 is null!");
        return salt;
    }

    salt.reserve(bytesSn1.size() + bytesSn2.size());
    salt.insert(salt.end(), bytesSn1.begin(), bytesSn1.end());
    salt.insert(salt.end(), bytesSn2.begin(), bytesSn2.end());

    return salt;
}

bool SecuritySessionManager::GetKeyByHiChain(std::shared_ptr<CoapSessionEntity> entity)
{
    if (entity == nullptr) {
        IOTC_LOGW("SecuritySessionManager::GetKeyByHiChain entity is null");
        return false;
    }

    if (mType_ == SecurityType::TYPE_GCM && !entity->GetSessionId().empty() &&
        entity->GetSessionId().length() == mSessionLen_ * 2) {
        IOTC_LOGI("SecuritySessionManager::GetKeyByHiChain init security SessionId.");
        auto tempSessionId = CommonUtil::ToBytesFromHex(entity->GetSessionId());
        if (tempSessionId.size() >= mSessionLen_) {
            for (size_t i = 0; i < mSessionLen_; ++i) {
                mSessionId_[i] = tempSessionId[i];
            }
        }
    }

    std::string saltString = entity->GetRandomNumberOne();
    auto salt = CommonUtil::ToBytesFromHex(saltString);
    if (salt.size() != SN_LEN) {
        IOTC_LOGW("SecuritySessionManager::GetKeyByHiChain salt is error!");
        return false;
    }

    auto secret = entity->GetHichainSecret();
    if (secret.empty() || secret.size() != DIGEST_LEN) {
        IOTC_LOGW("SecuritySessionManager::GetKeyByHiChain secret is error!");
        return false;
    }

    for (size_t i = 0; i < mPskKey_.size(); ++i) {
        mPskKey_[i] = secret[i];
    }

    auto ak16Start = secret.begin() + (secret.size() / 2);
    std::vector<uint8_t> ak16(ak16Start, secret.end());
    mHmacDigest_ = CryptoKdf::Pbkdf2HmacSha256(ak16, salt, COAP_SECURITY_DERIVE_ITERATOR_COUNT,
        CBC_SECURITY_DERIVE_KEY);
    if (mHmacDigest_.empty() || mHmacDigest_.size() != DIGEST_LEN) {
        IOTC_LOGW("SecuritySessionManager::GetKeyByHiChain hmac digest invalid");
        return false;
    }

    IOTC_LOGI("SecuritySessionManager::GetKeyByHiChain success");
    return true;
}

std::vector<uint8_t> SecuritySessionManager::EncryptDataByGcm(const std::string& data, const std::string& aad)
{
    std::vector<uint8_t> result;
    if (mType_ != SecurityType::TYPE_GCM) {
        IOTC_LOGW("SecuritySessionManager::EncryptDataByGcm type is not GCM!");
        return result;
    }

    if (mPskKey_.empty()) {
        IOTC_LOGW("SecuritySessionManager::EncryptDataByGcm mPskKey is null!");
        return result;
    }

    auto byteContent = CommonUtil::StringToUint8Array(data);
    if (byteContent.empty()) {
        IOTC_LOGW("SecuritySessionManager::EncryptDataByGcm byteContent is null");
        return result;
    }

    auto byteAad = CommonUtil::StringToUint8Array(aad);
    if (byteAad.empty()) {
        IOTC_LOGW("SecuritySessionManager::EncryptDataByGcm byteAad is null");
        return result;
    }

    auto iv = CryptoRandom::GenerateRandom(mIvLenGcm_);
    if (iv.empty()) {
        IOTC_LOGW("SecuritySessionManager::EncryptDataByGcm generate random failed");
        return result;
    }

    auto encryptResult = AesGcmUtil::Encrypt(byteContent, mPskKey_, iv, byteAad);
    if (encryptResult.empty()) {
        IOTC_LOGW("SecuritySessionManager::EncryptDataByGcm encrypt failed");
        return result;
    }

    result.resize(mIvLenGcm_ + encryptResult.size() + mSessionLen_);
    for (size_t i = 0; i < mIvLenGcm_; ++i) {
        result[i] = iv[i];
    }
    for (size_t i = 0; i < encryptResult.size(); ++i) {
        result[mIvLenGcm_ + i] = encryptResult[i];
    }
    for (size_t i = 0; i < mSessionLen_; ++i) {
        result[mIvLenGcm_ + encryptResult.size() + i] = mSessionId_[i];
    }

    return result;
}

std::string SecuritySessionManager::DecryptDataByGcm(const std::vector<uint8_t>& data, const std::string& aad)
{
    std::string emptyResult;
    if (mType_ != SecurityType::TYPE_GCM) {
        IOTC_LOGW("SecuritySessionManager::DecryptDataByGcm type is not GCM!");
        return emptyResult;
    }

    size_t minLength = mIvLenGcm_ + mSessionLen_;
    if (data.size() < minLength) {
        IOTC_LOGW("SecuritySessionManager::DecryptDataByGcm data length error!");
        return emptyResult;
    }

    if (mPskKey_.empty()) {
        IOTC_LOGW("SecuritySessionManager::DecryptDataByGcm mPskKey is null!");
        return emptyResult;
    }

    std::vector<uint8_t> iv(data.begin(), data.begin() + mIvLenGcm_);
    std::vector<uint8_t> cipherAndTag(data.begin() + mIvLenGcm_, data.end() - mSessionLen_);
    std::vector<uint8_t> sessionBytes(data.end() - mSessionLen_, data.end());

    if (mSessionId_ != sessionBytes) {
        IOTC_LOGW("SecuritySessionManager::DecryptDataByGcm session not equal.");
        return emptyResult;
    }

    auto byteAad = CommonUtil::StringToUint8Array(aad);
    if (byteAad.empty()) {
        IOTC_LOGW("SecuritySessionManager::DecryptDataByGcm byteAad is null");
        return emptyResult;
    }

    auto decryptResult = AesGcmUtil::Decrypt(cipherAndTag, mPskKey_, iv, byteAad);
    if (decryptResult.empty()) {
        IOTC_LOGW("SecuritySessionManager::DecryptDataByGcm decrypt failed");
        return emptyResult;
    }

    return std::string(decryptResult.begin(), decryptResult.end());
}

void SecuritySessionManager::Clear()
{
    IOTC_LOGI("SecuritySessionManager::Clear in");
    mPskKey_.clear();
    mHmacDigest_.clear();
}

} // namespace IotcManagement
} // namespace OHOS
