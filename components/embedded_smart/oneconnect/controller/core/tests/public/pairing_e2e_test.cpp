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
 * 配对与凭据签发的端到端测试（ctest 标签 e2e）。只经 DeviceManager
 * 公共接口进入；对端是真实的虚拟摄像头进程（官方设备侧组件 + 本仓库携带的
 * 0040/0090/0100/0110 四枚无云部署补丁）。「另一台未配对控制端」与「控制中枢重启」
 * 由 controller_cli 独立进程扮演（--kv-root 决定控制端身份），见其文件头注释。
 *
 * 场景：
 *   1 PairingWithFixedPinDeliversCredentialAndDeviceBecomesPaired
 *   2 SessionCanBeEstablishedRightAfterPairing                     补丁 0100 的能力
 *   3 CredentialSourceIsSwappable
 *   4 WrongPinFailsCleanlyAndPairingCanBeRetried
 *   5 SecondControllerCannotPairAfterFirstControllerPaired
 *   6 PairingSurvivesRebootOnBothSides
 */

#include "e2e_camera_fixture.h"
#include "e2e_pairing_fixture.h"

#include <functional>

namespace OHOS {
namespace IotcManagement {
namespace tests {

namespace {

/* 配网进度状态（BuildRegisterStatus 的取值，经进度回调 data 的 status 字段）。 */
constexpr int32_t kRegisterStatusReady = 101;
constexpr int32_t kRegisterStatusConnectDeviceSuccess = 102;
constexpr int32_t kRegisterStatusNetworkSetSuccess = 103;

/* 固定凭据签发方（换凭据来源测试用）：换的是来源，协议流程不变。 */
class FixedCredentialIssuer : public ICredentialIssuer {
public:
    bool IssueCredential(const DeviceInfo& device, AuthInfo& credential) override
    {
        (void)device;
        credential.devId = "p04-fixed-dev-0001";
        credential.authCodeId = "0102030405060708090a0b0c0d0e0f10";
        credential.authCode = "00112233445566778899aabbccddeeff";
        credential.uidHash = "CCDDEEFF00112233445566778899AABB";
        return true;
    }
};

} // namespace

/* 配对 e2e 的夹具基类：CLI 辅助与通用步骤都在共享基座（e2e_pairing_fixture.h）。 */
class PairingE2eTest : public PairingSessionE2eTest {};

/*
 * 场景一：固定开发 PIN 配对成功——SPEKE 协商后凭据经官方配网
 * 报文交付；重扫后设备进入已配对状态：设备标识符从「空」变为控制中枢签发的 devId，
 * 其余身份（udid/产品标识/序列号）不变。
 */
TEST_F(PairingE2eTest, PairingWithFixedPinDeliversCredentialAndDeviceBecomesPaired)
{
    auto vc = StartVirtualCamera("VC-P04-110101");
    ASSERT_NE(nullptr, vc);
    InitInitialized();
    DeviceManager manager;

    auto issuer = std::make_shared<RecordingDefaultIssuer>();
    SetCredentialIssuer(issuer);

    DeviceInfo before;
    ASSERT_TRUE(ScanFirstDevice(manager, &before, "VC-P04-110101"));
    EXPECT_TRUE(before.deviceId.empty()) << "配对前设备的 devId 应为空";

    auto waiter = StartPairing(manager, before, "01234567");
    ASSERT_TRUE(waiter->WaitFinal(30)) << "配对未在限定时间内出结果";
    ASSERT_EQ(err::kSuccess, waiter->FinalCode()) << "配对失败：" << waiter->FinalMsg();

    const auto progress = waiter->Progress();
    ASSERT_GE(progress.size(), 3u) << "应至少观察到三段配网进度";
    /* 进度回调的 data 是 {"status":N}（cJSON 紧凑输出），按字段精确匹配。 */
    EXPECT_NE(std::string::npos, progress[0].find("\"status\":" + std::to_string(kRegisterStatusReady)));
    EXPECT_NE(std::string::npos,
        progress[1].find("\"status\":" + std::to_string(kRegisterStatusConnectDeviceSuccess)));
    EXPECT_NE(std::string::npos,
        progress[2].find("\"status\":" + std::to_string(kRegisterStatusNetworkSetSuccess)));

    const auto after = ScanForDevices(manager);
    const DeviceInfo* physical = FindByUdid(after, before.udid);
    ASSERT_NE(nullptr, physical) << "重扫应包含配对前的原始设备标识";
    EXPECT_EQ(issuer->Issued().devId, physical->deviceId)
        << "配对后设备应上报控制中枢签发的 devId（官方配网报文交付的凭据已存储）";
    EXPECT_EQ(before.prodId, physical->prodId);
    EXPECT_EQ(before.deviceSn, physical->deviceSn);
    for (const auto& entry : after) {
        /* 网线上可能有非本测试的设备（并行的联调实例、真实摄像头），只断言
         * 本台设备的两个发现口应答：LAN 应答（原始 udid）与本地控应答（控制中枢
         * 签发的 devId 即其身份）。 */
        if (entry.udid != before.udid && entry.deviceId != issuer->Issued().devId) {
            continue;
        }
        EXPECT_EQ(issuer->Issued().devId, entry.deviceId)
            << "两个发现口的应答都应携带控制中枢签发的 devId（udid=" << entry.udid << "）";
    }
}

/*
 * 场景二（补丁 0100 的能力）：配对完成后无需重启设备，立即就能
 * 以凭据建立会话（sessMngr 注册，设备按已存 authCode 派生会话密钥）。
 */
TEST_F(PairingE2eTest, SessionCanBeEstablishedRightAfterPairing)
{
    auto vc = StartVirtualCamera("VC-P04-120201");
    ASSERT_NE(nullptr, vc);
    InitInitialized();
    DeviceManager manager;

    auto issuer = std::make_shared<RecordingDefaultIssuer>();
    SetCredentialIssuer(issuer);

    DeviceInfo device;
    ASSERT_TRUE(ScanFirstDevice(manager, &device, "VC-P04-120201"));
    auto waiter = StartPairing(manager, device, "01234567");
    ASSERT_TRUE(waiter->WaitFinal(30));
    ASSERT_EQ(err::kSuccess, waiter->FinalCode()) << "配对失败：" << waiter->FinalMsg();

    /* 重扫刷新发现缓存（补上 deviceId 与本地控应答里的凭据标识）。 */
    const auto rescanned = ScanForDevices(manager);
    const DeviceInfo* physical = FindByUdid(rescanned, device.udid);
    ASSERT_NE(nullptr, physical) << "重扫应包含配对前的原始设备标识";
    ASSERT_EQ(issuer->Issued().devId, physical->deviceId);

    auto connect = StartConnect(manager, *physical, issuer->Issued());
    int32_t code = -1;
    std::string msg;
    ASSERT_TRUE(connect->Wait(30, &code, &msg)) << "会话建立未在限定时间内出结果";
    EXPECT_EQ(err::kSuccess, code) << "配对后应能立即建立会话：" << msg;
}

/*
 * 场景三：凭据来源可替换——换一个固定凭据的来源（模拟云平台
 * 供给），协议流程的其余部分一个字不改，配对照样成功且设备存下的就是
 * 新来源给的凭据。
 */
TEST_F(PairingE2eTest, CredentialSourceIsSwappable)
{
    auto vc = StartVirtualCamera("VC-P04-130301");
    ASSERT_NE(nullptr, vc);
    InitInitialized();
    DeviceManager manager;

    SetCredentialIssuer(std::make_shared<FixedCredentialIssuer>());

    DeviceInfo device;
    ASSERT_TRUE(ScanFirstDevice(manager, &device, "VC-P04-130301"));
    auto waiter = StartPairing(manager, device, "01234567");
    ASSERT_TRUE(waiter->WaitFinal(30));
    ASSERT_EQ(err::kSuccess, waiter->FinalCode()) << "换来源后的配对失败：" << waiter->FinalMsg();

    const auto after = ScanForDevices(manager);
    const DeviceInfo* physical = FindByUdid(after, device.udid);
    ASSERT_NE(nullptr, physical) << "重扫应包含配对前的原始设备标识";
    EXPECT_EQ(std::string("p04-fixed-dev-0001"), physical->deviceId)
        << "设备应存下换用来源签发的凭据（devId 为其值）";
}

/*
 * 场景四：PIN 错误时配对以明确失败结束，随后可以立即重新发起并
 * 成功——失败不清扫现场、不卡后续。
 */
TEST_F(PairingE2eTest, WrongPinFailsCleanlyAndPairingCanBeRetried)
{
    auto vc = StartVirtualCamera("VC-P04-140401");
    ASSERT_NE(nullptr, vc);
    InitInitialized();
    DeviceManager manager;

    auto issuer = std::make_shared<RecordingDefaultIssuer>();
    SetCredentialIssuer(issuer);

    DeviceInfo device;
    ASSERT_TRUE(ScanFirstDevice(manager, &device, "VC-P04-140401"));

    auto wrong = StartPairing(manager, device, "99999999");
    ASSERT_TRUE(wrong->WaitFinal(30)) << "错误 PIN 的配对未在限定时间内失败";
    EXPECT_NE(err::kSuccess, wrong->FinalCode()) << "错误 PIN 的配对不应成功";
    EXPECT_FALSE(wrong->FinalMsg().empty()) << "失败应带明确的原因";

    /* 重新发起（同一台设备、正确的 PIN）：应成功。 */
    auto retry = StartPairing(manager, device, "01234567");
    ASSERT_TRUE(retry->WaitFinal(30)) << "重试配对未在限定时间内出结果";
    ASSERT_EQ(err::kSuccess, retry->FinalCode()) << "重试配对失败：" << retry->FinalMsg();

    const auto after = ScanForDevices(manager);
    const DeviceInfo* physical = FindByUdid(after, device.udid);
    ASSERT_NE(nullptr, physical) << "重扫应包含配对前的原始设备标识";
    EXPECT_EQ(issuer->Issued().devId, physical->deviceId) << "重试后设备应处于已配对状态";
}

/*
 * 场景五（2026-12-04 按官方行为改写）：A 配对成功后，另一台控制端 B
 * 无法把自己配成这台设备的控制端——B 的凭据写入被设备拒绝（uidHash 不一致，
 * 设备日志直接证据），B 也无法用它的凭据建立会话（凭据核对不过）；设备仍归 A。
 *
 * 设备侧 SPEKE peer 按源 IP 键控、A 的 peer 残留约 60–90 秒（协商窗 30 秒 +
 * 过期检查周期 30 秒），同机的 B 立即发起会撞上 A 的残留 peer 而超时——结果
 * 对、机制是环境造成的，所以等 peer 过期再发起，B 完整走到「uidHash 拒绝」
 * 这条真实路径（真机场景 B 不同 IP 本无此问题）。
 */
TEST_F(PairingE2eTest, SecondControllerCannotPairAfterFirstControllerPaired)
{
    auto vc = StartVirtualCamera("VC-P04-150501");
    ASSERT_NE(nullptr, vc);
    InitInitialized();
    DeviceManager manager;

    auto issuer = std::make_shared<RecordingDefaultIssuer>();
    SetCredentialIssuer(issuer);

    DeviceInfo device;
    ASSERT_TRUE(ScanFirstDevice(manager, &device, "VC-P04-150501"));
    auto waiter = StartPairing(manager, device, "01234567");
    ASSERT_TRUE(waiter->WaitFinal(30));
    ASSERT_EQ(err::kSuccess, waiter->FinalCode()) << "A 的配对失败：" << waiter->FinalMsg();
    const AuthInfo aCredential = issuer->Issued();

    /* 等 A 的 SPEKE peer 在设备侧过期（上限 100 秒覆盖 60 秒过期 + 30 秒检查周期）。 */
    std::this_thread::sleep_for(std::chrono::seconds(100));

    /* B：独立进程、独立 kv-root（独立 PUUID/uidHash）的默认签发方。 */
    const auto pairing = RunControllerCli({"--action", "pair", "--sn", "VC-P04-150501",
        "--pin", "01234567", "--cred-out", tempDir_->Path() + "/ctrlB.cred", "--timeout", "60"}, 150);
    EXPECT_NE(0, pairing.exitCode) << "B 的配对不应成功";
    const std::string failMarker = "pair fail code=";
    const size_t failPos = pairing.output.find(failMarker);
    ASSERT_NE(std::string::npos, failPos) << "B 应有明确的失败结果，输出：\n" << pairing.output;
    const int32_t reportedCode = std::atoi(pairing.output.c_str() + failPos + failMarker.length());
    /* 设备侧协议错误码为负区间（凭据写入被拒的应答码），区别于控制端本地的
       正数错误码——负值即「设备的明确拒绝」如实透传到了调用方（修复 3）。 */
    EXPECT_LT(reportedCode, 0)
        << "B 的失败应来自设备侧拒绝（负值设备错误码），实际输出：\n" << pairing.output;
    EXPECT_NE(std::string::npos, pairing.output.find("cred-out")) << "B 应已签出自己的凭据（供下一步碰壁）";
    ASSERT_NE(std::string::npos, vc->LogTail(5000).find("uidhash not match"))
        << "设备侧应有 uidHash 拒绝的直接证据（dev_svc_auth_setup.c 的日志）";

    /* B 拿它的凭据建立会话：凭据核对不过（devId 不是这台设备已配的 A）。 */
    const auto connecting = RunControllerCli({"--action", "connect",
        "--udid", device.udid, "--cred-in", tempDir_->Path() + "/ctrlB.cred",
        "--timeout", "60"}, 150);
    EXPECT_NE(0, connecting.exitCode) << "B 的会话请求不应成功";
    EXPECT_NE(std::string::npos,
        connecting.output.find("code=" + std::to_string(err::kAuthInvalid)))
        << "B 应被凭据核对拒绝（IOTC_CONNECT_ERR_AUTH_INVALID），实际输出：\n"
        << connecting.output;

    /* 设备仍归 A：重扫上报 A 的 devId，且 A 仍能建立会话。 */
    const auto after = ScanForDevices(manager);
    const DeviceInfo* physical = FindByUdid(after, device.udid);
    ASSERT_NE(nullptr, physical) << "重扫应包含配对前的原始设备标识";
    EXPECT_EQ(aCredential.devId, physical->deviceId) << "被 B 碰壁后设备应仍归 A";
    auto connect = StartConnect(manager, *physical, aCredential);
    int32_t code = -1;
    std::string msg;
    ASSERT_TRUE(connect->Wait(30, &code, &msg));
    EXPECT_EQ(err::kSuccess, code) << "A 的会话不应受 B 的影响：" << msg;
}

/*
 * 场景六：双方重启后无需重新配对——设备重启（同一数据目录，凭据
 * 持久化、开机即监听 5686），控制中枢以「重启后的新进程」（controller_cli）凭
 * 应用侧保管的既有凭据直接重建会话；设备重扫仍上报原 devId，没有任何新配对
 * 发生。
 */
TEST_F(PairingE2eTest, PairingSurvivesRebootOnBothSides)
{
    auto vc = StartVirtualCamera("VC-P04-160601");
    ASSERT_NE(nullptr, vc);
    InitInitialized();
    DeviceManager manager;

    auto issuer = std::make_shared<RecordingDefaultIssuer>();
    SetCredentialIssuer(issuer);

    DeviceInfo device;
    ASSERT_TRUE(ScanFirstDevice(manager, &device, "VC-P04-160601"));
    auto waiter = StartPairing(manager, device, "01234567");
    ASSERT_TRUE(waiter->WaitFinal(30));
    ASSERT_EQ(err::kSuccess, waiter->FinalCode()) << "配对失败：" << waiter->FinalMsg();
    const AuthInfo aCredential = issuer->Issued();

    /* 控制中枢应用侧的凭据保管（重启后凭它重建会话）。 */
    const std::string credFile = tempDir_->Path() + "/controller-credential.txt";
    WriteCredentialFile(credFile, aCredential);

    /* 设备重启：停掉进程，再以同一身份与数据目录启动。 */
    vc->Stop();
    vc = StartVirtualCamera("VC-P04-160601");
    ASSERT_NE(nullptr, vc);

    /* 控制中枢重启：新进程（controller_cli）+ 既有凭据，不重新配对。 */
    const auto connecting = RunControllerCli({"--action", "connect",
        "--udid", device.udid, "--cred-in", credFile, "--timeout", "60"}, 150);
    EXPECT_EQ(0, connecting.exitCode) << "重启后凭既有凭据应能重建会话，输出：\n"
                                     << connecting.output;
    EXPECT_NE(std::string::npos, connecting.output.find("connect ok"));

    /* 设备侧重启后配对态仍在（无重新配对发生）：devId 仍是控制中枢签发的那个。 */
    const auto after = ScanForDevices(manager);
    const DeviceInfo* physical = FindByUdid(after, device.udid);
    ASSERT_NE(nullptr, physical) << "重启后重扫应包含配对前的原始设备标识";
    EXPECT_EQ(aCredential.devId, physical->deviceId)
        << "设备重启后应保持配对状态（存储里的凭据未变）";
}

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS
