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
 * 配对凭据签发方的装配实现（进程内全局一份）。
 * 签发本身（控制中枢生成凭据，由配对入口在交付时交给设备）在 LocalCredentialIssuer::IssueCredential 里；
 * 配对入口是 DeviceManager::ConfigureNetwork。
 */

#include "oneconnect_credential.h"

#include <mutex>

#include "crypto_random.h"
#include "crypto_sha256.h"
#include "iotc_log.h"
#include "local_coap_client.h"

namespace OHOS {
namespace IotcManagement {
namespace {
std::mutex g_issuerMutex;
std::shared_ptr<ICredentialIssuer> g_issuer;
} // namespace

bool LocalCredentialIssuer::IssueCredential(const DeviceInfo& device, AuthInfo& credential)
{
    /* 凭据内容只由控制端身份与随机数决定，与目标设备无关；device 仅满足
     * 接缝契约（实现可按设备差异化签发）。 */
    (void)device;
    const std::string controllerId = GetLocalCoapPuuid();
    if (controllerId.empty()) {
        IOTC_LOGE("LocalCredentialIssuer controller identity is unavailable");
        return false;
    }
    credential.devId = CryptoRandom::GenerateRandomHexString(16);
    credential.authCodeId = CryptoRandom::GenerateRandomHexString(16);
    credential.authCode = CryptoRandom::GenerateRandomHexString(16);
    credential.uidHash = CryptoSha256::CalcSha256HexString(controllerId);
    if (credential.devId.empty() || credential.authCodeId.empty() || credential.authCode.empty() ||
        credential.uidHash.empty()) {
        IOTC_LOGE("LocalCredentialIssuer generate credential failed");
        return false;
    }
    return true;
}

void SetCredentialIssuer(std::shared_ptr<ICredentialIssuer> issuer)
{
    std::lock_guard<std::mutex> lock(g_issuerMutex);
    g_issuer = std::move(issuer);
}

std::shared_ptr<ICredentialIssuer> GetCredentialIssuer()
{
    std::lock_guard<std::mutex> lock(g_issuerMutex);
    return g_issuer;
}

} // namespace IotcManagement
} // namespace OHOS
