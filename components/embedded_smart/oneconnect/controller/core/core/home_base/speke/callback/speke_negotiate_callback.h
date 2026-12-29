/*
 * Copyright (c) 2025-2025 Huawei Device Co., Ltd.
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

#ifndef SPEKE_NEGOTIATE_CALLBACK_H
#define SPEKE_NEGOTIATE_CALLBACK_H

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include "security_cipher.h"

namespace OHOS {
namespace IotcManagement {

/**
 * Speke协商回调接口
 */
class SpekeNegotiateCallback {
public:
    virtual ~SpekeNegotiateCallback() = default;

    /**
     * speke协商成功函数
     *
     * @param securityCipher speke协商生成的对象
     */
    virtual void OnSuccess(std::shared_ptr<SecurityCipher> securityCipher) = 0;

    /**
     * speke协商失败函数
     *
     * @param errorCode 协商错误码
     * @param errorMessage 协商错误信息
     */
    virtual void OnFailure(int32_t errorCode, const std::string& errorMessage) = 0;

    /**
     * speke发送给对端数据函数
     *
     * @param peerData 送给对端的数据
     */
    virtual void ToPeerData(const std::string& peerData) = 0;
};

struct SpekeNegotiateCallbackImpl : public SpekeNegotiateCallback {
    std::function<void(std::shared_ptr<SecurityCipher>)> onSuccess;
    std::function<void(int32_t, const std::string&)> onFailure;
    std::function<void(const std::string&)> toPeerData;

    void OnSuccess(std::shared_ptr<SecurityCipher> securityCipher) override {
        if (onSuccess) {
            onSuccess(securityCipher);
        }
    }

    void OnFailure(int32_t errorCode, const std::string& errorMessage) override {
        if (onFailure) {
            onFailure(errorCode, errorMessage);
        }
    }

    void ToPeerData(const std::string& peerData) override {
        if (toPeerData) {
            toPeerData(peerData);
        }
    }
};

class SpekeNegotiateCallbackEmpty : public SpekeNegotiateCallback {
public:
    void OnSuccess(std::shared_ptr<SecurityCipher>) override {}
    void OnFailure(int32_t, const std::string&) override {}
    void ToPeerData(const std::string&) override {}
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SPEKE_NEGOTIATE_CALLBACK_H
