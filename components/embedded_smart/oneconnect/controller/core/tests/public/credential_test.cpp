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
 * 配对凭据来源接缝测试：
 * 签发方可替换、可清除；协议核心不绑死凭据来源。
 */

#include "test_support.h"

namespace OHOS {
namespace IotcManagement {
namespace tests {

namespace {

class StubCredentialIssuer : public ICredentialIssuer {
public:
    bool IssueCredential(const DeviceInfo& device, AuthInfo& credential) override
    {
        credential.devId = device.deviceId;
        credential.authCodeId = "stub-auth-code-id";
        credential.authCode = "00112233445566778899aabbccddeeff";
        credential.uidHash = "";
        issued_ = true;
        return true;
    }

    bool Issued() const { return issued_; }

private:
    bool issued_ = false;
};

} // namespace

TEST_F(PublicInterfaceTest, CredentialIssuerIsReplaceable)
{
    // 默认没有装配签发方。
    EXPECT_EQ(nullptr, GetCredentialIssuer());

    auto issuer = std::make_shared<StubCredentialIssuer>();
    SetCredentialIssuer(issuer);
    EXPECT_EQ(issuer, GetCredentialIssuer());

    // 可替换：装第二个签发方。
    auto replacement = std::make_shared<StubCredentialIssuer>();
    SetCredentialIssuer(replacement);
    EXPECT_EQ(replacement, GetCredentialIssuer());
    EXPECT_NE(issuer, GetCredentialIssuer());

    // 可清除。
    SetCredentialIssuer(nullptr);
    EXPECT_EQ(nullptr, GetCredentialIssuer());
}

TEST_F(PublicInterfaceTest, CredentialIssuerContractCarriesAuthInfoShape)
{
    auto issuer = std::make_shared<StubCredentialIssuer>();
    SetCredentialIssuer(issuer);

    DeviceInfo device;
    device.deviceId = "device_002";
    AuthInfo credential;
    ASSERT_TRUE(issuer->IssueCredential(device, credential));
    // 凭据字段与上游配对请求里的 AuthInfo 一一对应。
    EXPECT_EQ("device_002", credential.devId);
    EXPECT_EQ("stub-auth-code-id", credential.authCodeId);
    EXPECT_FALSE(credential.authCode.empty());
}

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS
