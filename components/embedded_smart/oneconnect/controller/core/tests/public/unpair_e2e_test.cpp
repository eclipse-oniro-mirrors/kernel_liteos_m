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
 * 「解除配对」命令的端到端测试（设备侧半边）（ctest 标签 e2e）。
 * 跨项目契约见 docs/contracts/unpair-command.md：服务 cust.detection 同族的
 * cust.unpair，特征 {"unpair":1}；指令经 customSecData 通道以**字符状态数组**
 * 下发（设备 E2eCtrlMsgProcess 的数组语义，与指令通道的载荷对齐结论一致），
 * 设备 put 回调校验后延迟调 IotcOhRestore（清配对数据，含补丁 0120/0130）
 * 并以进程退出模拟重启。本文件用独立字面值断言契约，不重算实现。
 *
 * 场景：
 *   1 UnpairCommandRestoresDeviceAndExits         命令链路 + 设备回未配对
 *   2 RestartedDeviceIsDiscoverableAndRepairable  重扫在列 + 重新配对可恢复
 *   3 RejectedUnpairValueLeavesDeviceRunning      非法特征值被拒、不执行
 */

#include "e2e_pairing_fixture.h"

namespace OHOS {
namespace IotcManagement {
namespace tests {

namespace {

/* 契约的独立字面值（来源见各注释；不引入协议核心内部头）。 */
constexpr const char* kEventNameDataReport = "onDeviceDataChanged"; // docs/api.md 对外契约
constexpr const char* kUnpairServiceId = "cust.unpair";             // 命令契约文档 §1
constexpr const char* kSwitchServiceId = "switch";                 // 官方样例服务（激活用）
constexpr const char* kPersonServiceId = "cust.detection";         // 事件契约文档 §1

} // namespace

class UnpairE2eTest : public PairingSessionE2eTest {
protected:
    /*
     * 订阅并激活（官方顺序：订阅在前、指令在后）。激活指令取正确的数组形状
     * （契约文档 §2），设备侧 put 成功并回读上报——顺带等这条反馈到达，
     * 激活产物（开关状态上报）便确定性落账，后续「静默/按服务过滤」的断言
     * 不会与它赛跑。收到回读上报本身就证明会话活跃（设备只向会话活跃的
     * 控制端上报）。
     */
    void SubscribeAndActivate(const std::shared_ptr<ConnectSession>& session,
        const std::shared_ptr<CollectingEventObserver>& observer)
    {
        ASSERT_EQ(err::kSuccess, session->SubscribeEvent(observer))
            << "配对建会话后订阅应成功";
        EXPECT_EQ(err::kSuccess, session->SendCommand("customSecData",
            R"([{"sid":"switch","data":{"on":1}}])"))
            << "订阅后的首条指令应提交成功";
        ASSERT_TRUE(camera_->WaitForLog("local sess active", 30))
            << "设备侧未进入会话活跃；实例日志末尾：\n" << camera_->LogTail(5000);
        ASSERT_TRUE(observer->WaitForSid(kSwitchServiceId, 30))
            << "激活指令的状态回读上报未到达（官方反馈环）；实例日志末尾：\n"
            << camera_->LogTail(5000);
    }
};

/*
 * 场景一：配对建会话后发「解除配对」命令——设备回执（PUT 成功的回读上报，
 * 官方反馈环）到达观察者，设备侧执行恢复（清配对数据）并以进程退出模拟
 * 重启。
 */
TEST_F(UnpairE2eTest, UnpairCommandRestoresDeviceAndExits)
{
    auto issuer = std::make_shared<RecordingDefaultIssuer>();
    SetCredentialIssuer(issuer);
    InitInitialized();
    DeviceManager manager;

    DeviceInfo device;
    const std::shared_ptr<ConnectSession> session =
        PairAndConnect(manager, issuer, "VC-P07-210101", &device);
    ASSERT_NE(nullptr, session);

    auto observer = std::make_shared<CollectingEventObserver>();
    SubscribeAndActivate(session, observer);

    EXPECT_EQ(err::kSuccess, session->SendCommand("customSecData",
        R"([{"sid":"cust.unpair","data":{"unpair":1}}])"))
        << "解除配对命令应提交成功（提交成功不代表设备执行，回执见下）";

    /* 命令回执：设备 put 成功后的回读上报（边沿触发的命令无状态语义，
     * 回读恒为未挂起态）。 */
    ASSERT_TRUE(observer->WaitForSid(kUnpairServiceId, 30))
        << "30 秒内未收到解除配对回执；实例日志末尾：\n" << camera_->LogTail(5000);
    const auto receipts = observer->RecordsOfSid(kUnpairServiceId);
    ASSERT_EQ(1u, receipts.size());
    EXPECT_EQ(device.udid, receipts[0].udid) << "回执应携带来源设备标识（udid）";
    EXPECT_EQ(kEventNameDataReport, receipts[0].eventName);
    EXPECT_NE(std::string::npos, receipts[0].data.find(R"("unpair":0)"))
        << "回执载荷应为回读状态 {\"unpair\":0}，实际：" << receipts[0].data;

    /* 设备侧：恢复（清配对数据）成功完成（返回值钉死为 0——失败也会打
     * 「unpair restore ret N」，只匹配前缀会放过失败），随后以进程退出
     * 模拟重启。 */
    ASSERT_TRUE(camera_->WaitForLog("unpair restore ret 0", 30))
        << "设备侧未执行恢复或恢复失败；实例日志末尾：\n" << camera_->LogTail(5000);
    int exitCode = -1;
    ASSERT_TRUE(camera_->WaitExited(30, &exitCode))
        << "恢复后实例应退出（模拟设备重启）；实例日志末尾：\n" << camera_->LogTail(5000);
    EXPECT_EQ(0, exitCode) << "模拟重启应为正常退出（exit 0）";
}

/*
 * 场景二（移除后重新扫描，设备出现在可发现列表；重新配对可以恢复）：
 * 解除配对 → 控制中枢侧删记录（顺序按约定：先命令后删记录）→ 设备以
 * 同一数据目录重启 → 重扫在列 → 重新 PIN 配对 → 建会话 → 事件链恢复。
 * 「不出现在已接入列表」的界面断言由设备管理的电脑版测试覆盖（tests/pc/）；核心侧等价物是
 * Release 删记录成功 + 旧会话随 Release 失效、重配拿到全新凭据。
 */
TEST_F(UnpairE2eTest, RestartedDeviceIsDiscoverableAndRepairable)
{
    auto issuer = std::make_shared<RecordingDefaultIssuer>();
    SetCredentialIssuer(issuer);
    InitInitialized();
    DeviceManager manager;

    DeviceInfo device;
    const std::shared_ptr<ConnectSession> session =
        PairAndConnect(manager, issuer, "VC-P07-220201", &device);
    ASSERT_NE(nullptr, session);
    /* 配对后签发的凭据留一份（重配后须是全新签发，而非旧凭据复用）。 */
    const AuthInfo firstCredential = issuer->Issued();
    ASSERT_FALSE(firstCredential.devId.empty());

    auto observer = std::make_shared<CollectingEventObserver>();
    SubscribeAndActivate(session, observer);

    EXPECT_EQ(err::kSuccess, session->SendCommand("customSecData",
        R"([{"sid":"cust.unpair","data":{"unpair":1}}])"));
    ASSERT_TRUE(camera_->WaitForLog("unpair restore", 30))
        << "设备侧未执行恢复；实例日志末尾：\n" << camera_->LogTail(5000);
    ASSERT_TRUE(camera_->WaitExited(30, nullptr))
        << "恢复后实例应退出（模拟设备重启）";

    /*
     * 移除的收尾（顺序按约定与应用语义）：先向设备发命令（上方），再退订
     * 事件、删控制中枢侧记录。退订同时停掉控制端的 5683 事件监听——同机部署
     * （e2e 的形态）下该监听会截胡发往本机 5683 的单播（重配的 SPEKE POST
     * 就打在 5683 上）；真机异机部署无此遮挡，退订仍是移除设备的正确语义。
     */
    EXPECT_EQ(err::kSuccess, session->UnsubscribeEvent()) << "移除设备应先退订事件";
    EXPECT_EQ(err::kSuccess, session->Release()) << "删除控制中枢侧设备记录应成功";
    /* 应用在移除完成（FinishRemove）时清扫描缓存——本用例按同一
     * 时序调用（凭据纪元边界；旧纪元条目会阻断新 devId 重配后的重连，
     * 见 scan_cache_test.cpp 的特征测试）。 */
    manager.ClearScanCache();

    /* 设备重启回来：同 sn、同数据目录（凭据已清），独立日志文件。 */
    auto restarted = std::make_unique<VirtualCameraInstance>(VirtualCameraBinaryPath(),
        "VC-P07-220201", "00414", tempDir_->Path() + "/vc/data",
        tempDir_->Path() + "/vc/vc-restart.log");
    ASSERT_TRUE(restarted->WaitReady(30))
        << "重启后的虚拟摄像头未就绪：" << restarted->SpawnError()
        << "\n实例日志末尾：\n" << restarted->LogTail();
    camera_ = std::move(restarted);

    /* 重扫：同一台设备回到可发现列表（未配对形态，单发现口应答）。 */
    DeviceInfo rediscovered;
    ASSERT_TRUE(ScanFirstDevice(manager, &rediscovered, "VC-P07-220201"))
        << "重启后的设备应重新出现在可发现列表";
    EXPECT_EQ(device.udid, rediscovered.udid) << "设备应重新出现在可发现列表";

    /*
     * 设备真回未配对的直接证据：陌生控制端（独立 kv-root 的 CLI，发现缓存
     * 与身份全新）扫描，应答里 devId 应为空——LAN 应答的 devId 直接读自
     * 设备侧已存凭据（LanSearchAddDevid：auth info 不存在才发空串），为空
     * 即凭据已清、绑定态解除。本进程的发现缓存会保留旧 devId（合并策略
     * 取更优字段），不能作证。
     */
    {
        const auto strangerScan = RunControllerCli({"--action", "scan", "--timeout", "30"}, 60,
            tempDir_->Path() + "/stranger-kv");
        ASSERT_EQ(0, strangerScan.exitCode) << "陌生控制端扫描失败，输出：\n" << strangerScan.output;
        /* CLI 的设备行以 VC-CLI 开头（协议日志里也有 sn=，别抓错行）。 */
        const std::string needle = "VC-CLI scan udid=";
        const std::string snNeedle = "sn=" + MaskedSnForDiscovery("VC-P07-220201");
        std::string line;
        size_t pos = 0;
        while ((pos = strangerScan.output.find(needle, pos)) != std::string::npos) {
            const size_t lineBegin = pos;
            const size_t lineEnd = strangerScan.output.find('\n', pos);
            const std::string candidate = strangerScan.output.substr(lineBegin,
                lineEnd == std::string::npos ? std::string::npos : lineEnd - lineBegin);
            if (candidate.find(snNeedle) != std::string::npos) {
                line = candidate;
                break;
            }
            pos = lineEnd == std::string::npos ? std::string::npos : lineEnd + 1;
        }
        ASSERT_FALSE(line.empty())
            << "陌生控制端应发现重启后的设备，输出：\n" << strangerScan.output;
        const size_t devIdPos = line.find("devId=");
        ASSERT_NE(std::string::npos, devIdPos) << "扫描行缺 devId 字段：" << line;
        const size_t devIdEnd = line.find(' ', devIdPos);
        const size_t devIdLen = devIdEnd == std::string::npos
            ? std::string::npos
            : devIdEnd - devIdPos - strlen("devId=");
        const std::string devId =
            line.substr(devIdPos + strlen("devId="), devIdLen);
        EXPECT_TRUE(devId.empty()) << "解除配对并重启后，设备对陌生控制端应处于未配对态"
                                   << "（devId 应为空），实际：" << line;
    }

    /* 重新配对（PIN）→ 重扫补 deviceId → 凭据建会话。 */
    auto pairing = StartPairing(manager, rediscovered, "01234567");
    ASSERT_TRUE(pairing->WaitFinal(30));
    EXPECT_EQ(err::kSuccess, pairing->FinalCode())
        << "重新配对应成功：" << pairing->FinalMsg()
        << "\n重启实例日志末尾：\n" << camera_->LogTail(5000);
    /* 重配拿到的是全新签发的凭据（控制中枢侧的「已接入」记录已删、旧凭据
     * 作废——设备侧旧凭据已清，新凭据经完整配网流程重新交付）。 */
    EXPECT_NE(firstCredential.devId, issuer->Issued().devId)
        << "重新配对应签发全新凭据，而不是复用解除配对前的旧凭据";

    const auto rescan = ScanForDevices(manager);
    const DeviceInfo* physical = FindByUdid(rescan, rediscovered.udid);
    ASSERT_NE(nullptr, physical) << "重配后重扫未找到设备";
    auto connect = StartConnect(manager, *physical, issuer->Issued());
    int32_t code = -1;
    std::string msg;
    ASSERT_TRUE(connect->Wait(30, &code, &msg));
    EXPECT_EQ(err::kSuccess, code) << "重配后建会话失败：" << msg;
    const std::shared_ptr<ConnectSession> renewed = connect->Session();
    ASSERT_NE(nullptr, renewed);

    /* 事件链恢复的证明：重配会话上订阅，收到「有人经过」事件。 */
    auto renewedObserver = std::make_shared<CollectingEventObserver>();
    SubscribeAndActivate(renewed, renewedObserver);
    ASSERT_TRUE(camera_->SendLine("person")) << "触发上报失败（实例已退出？）";
    ASSERT_TRUE(renewedObserver->WaitForSid(kPersonServiceId, 30))
        << "重配后事件链未恢复；实例日志末尾：\n" << camera_->LogTail(5000);
    const auto events = renewedObserver->RecordsOfSid(kPersonServiceId);
    ASSERT_EQ(1u, events.size());
    EXPECT_NE(std::string::npos, events[0].data.find(R"("cust.personPassed")"))
        << "重配后应收到「有人经过」事件，实际：" << events[0].data;
}

/*
 * 场景三（负例）：特征值非法（unpair:0）的命令被设备侧拒绝——无回执上报、
 * 不执行恢复、进程存活。提交层仍成功（拒绝发生在设备侧，这是 SendCommand
 * 「返回值只表示提交结果」的语义）。
 */
TEST_F(UnpairE2eTest, RejectedUnpairValueLeavesDeviceRunning)
{
    auto issuer = std::make_shared<RecordingDefaultIssuer>();
    SetCredentialIssuer(issuer);
    InitInitialized();
    DeviceManager manager;

    DeviceInfo device;
    const std::shared_ptr<ConnectSession> session =
        PairAndConnect(manager, issuer, "VC-P07-230301", &device);
    ASSERT_NE(nullptr, session);

    auto observer = std::make_shared<CollectingEventObserver>();
    SubscribeAndActivate(session, observer);

    EXPECT_EQ(err::kSuccess, session->SendCommand("customSecData",
        R"([{"sid":"cust.unpair","data":{"unpair":0}}])"))
        << "载荷非法的命令仍应提交成功（拒绝发生在设备侧）";

    EXPECT_TRUE(observer->SilenceFor(5))
        << "被拒的命令不应产生回执上报（PUT 被拒即无回读）；已收到的记录：\n"
        << [&observer]() {
               std::string dump;
               for (const auto& record : observer->Records()) {
                   dump += record.udid + " " + record.data + "\n";
               }
               return dump.empty() ? std::string("(无)") : dump;
           }();

    EXPECT_TRUE(camera_->IsAlive()) << "被拒的命令不应触发恢复（进程不应退出）";
    EXPECT_EQ(std::string::npos, camera_->LogTail(20000).find("unpair restore"))
        << "日志不应出现恢复记录；实例日志末尾：\n" << camera_->LogTail(5000);
}

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS
