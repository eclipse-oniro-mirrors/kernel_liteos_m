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
 * 配对凭据的可替换来源（对外新增的接缝，见 docs/api.md「能力二：配对」）：
 * 上游把凭据当作调用方传入的普通参数（AuthInfo），官方流程里凭据由云平台签发。
 * 第一版不部署云平台，凭据由控制中枢自己签发；为以后接入云平台时不用重写协议核心，
 * "凭据从哪里来"在这里做成可替换的一步。控制中枢自行签发的默认签发方（LocalCredentialIssuer）
 * 与装配函数都在本组文件里（oneconnect_credential.cpp）。
 */

#ifndef ONECONNECT_CREDENTIAL_H
#define ONECONNECT_CREDENTIAL_H

#include <memory>
#include <string>
#include "iotc_management.h"

namespace OHOS {
namespace IotcManagement {

/*
 * 配对凭据签发方。字段含义与上游配对请求里的 AuthInfo 一致：
 * - devId：目标设备的 deviceId（扫描结果给出）；
 * - authCodeId / authCode：设备本地校验所用的凭据对；
 * - uidHash：预留的用户标识哈希（第一版可留空）。
 */
class ICredentialIssuer {
public:
    virtual ~ICredentialIssuer() = default;

    /*
     * 为目标设备签发配对凭据。返回 false 表示本次不签发
     * （例如设备不需要凭据、或改走 PIN/SPEKE 路径），调用方按未签发处理。
     */
    virtual bool IssueCredential(const DeviceInfo& device, AuthInfo& credential) = 0;
};

/*
 * 控制中枢自签发的默认签发方。字段格式受设备侧
 * 缓冲上限约束（comm_def.h：devId≤40、authCodeId≤32、uidHash≤64；authCode
 * 为 16 字节是规格 9.2.5.3 的定长，hex 后 32 位）：
 * - devId / authCodeId / authCode：各为 16 字节随机数转 32 位小写 hex；
 * - uidHash：本机控制端标识（PUUID，经键值存储跨重启稳定）的 sha256（64 位
 *   大写 hex，核心 CryptoSha256 的十六进制规范）。因此同一台控制中枢重新签发的
 *   凭据可被设备接受，另一台控制中枢的凭据写入会被设备拒绝（uidHash 不一致）。
 */
class LocalCredentialIssuer : public ICredentialIssuer {
public:
    bool IssueCredential(const DeviceInfo& device, AuthInfo& credential) override;
};

/* 装配签发方；传 nullptr 清除。进程内全局一份。 */
void SetCredentialIssuer(std::shared_ptr<ICredentialIssuer> issuer);
std::shared_ptr<ICredentialIssuer> GetCredentialIssuer();

} // namespace IotcManagement
} // namespace OHOS

#endif // ONECONNECT_CREDENTIAL_H
