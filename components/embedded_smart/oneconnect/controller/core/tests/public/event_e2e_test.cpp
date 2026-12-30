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
 * 「有人经过」事件上报的端到端测试（ctest 标签 e2e）。复用
 * 「配对 → 凭据建会话」基座（e2e_pairing_fixture.h，含事件观察者与通用布置），
 * 之后在会话上 SubscribeEvent，经虚拟摄像头的 stdin 行协议触发上报，断言公开
 * 回调收到的内容。事件的线形状契约见 docs/contracts/person-passed-event.md（两项目
 * 共用），测试按该文档的独立字面值断言。
 *
 * 场景：
 *   1 PersonPassedEventIsDeliveredWithSourceDeviceAndContractShape
 *   2 BurstReportsAreAllReceivedInOrderWithoutLoss
 *   3 ReportsFromUnpairedDeviceAreIgnored
 */

#include "e2e_camera_fixture.h" // S3 直接构造 VirtualCameraInstance（并排实例）
#include "e2e_pairing_fixture.h"

#include <algorithm>

namespace OHOS {
namespace IotcManagement {
namespace tests {

namespace {

/* 事件契约的独立字面值（来源见各注释；不引入协议核心内部头）。 */
constexpr const char* kEventNameDataReport = "onDeviceDataChanged"; // docs/api.md 对外契约
constexpr const char* kPersonServiceId = "cust.detection";          // 事件定义文档 §1
constexpr const char* kPersonEventType = "cust.personPassed";       // 事件定义文档 §1
constexpr const char* kSwitchServiceId = "switch";                 // 官方样例服务（激活指令）
constexpr size_t kPersonEventIdLen = 24;                            // 事件定义文档 §2（建议 24 hex）

/* 从 JSON 文本里取字符串字段的值（紧凑输出、无转义嵌套的简单场景）。 */
std::string JsonStringValue(const std::string& text, const std::string& key)
{
    const std::string needle = "\"" + key + "\":\"";
    const size_t pos = text.find(needle);
    if (pos == std::string::npos) {
        return "";
    }
    const size_t begin = pos + needle.size();
    const size_t end = text.find('"', begin);
    if (end == std::string::npos) {
        return "";
    }
    return text.substr(begin, end - begin);
}

/* 从 JSON 文本里取数值字段（正整数；缺省返回 -1）。 */
int64_t JsonNumberValue(const std::string& text, const std::string& key)
{
    const std::string needle = "\"" + key + "\":";
    const size_t pos = text.find(needle);
    if (pos == std::string::npos) {
        return -1;
    }
    return std::strtoll(text.c_str() + pos + needle.size(), nullptr, 10);
}

bool IsLowerHexOf(const std::string& value, size_t expectedLen)
{
    if (value.size() != expectedLen) {
        return false;
    }
    for (char c : value) {
        const bool isDigit = c >= '0' && c <= '9';
        const bool isHex = c >= 'a' && c <= 'f';
        if (!isDigit && !isHex) {
            return false;
        }
    }
    return true;
}

} // namespace

class EventE2eTest : public PairingSessionE2eTest {
protected:
    /*
     * 订阅并激活会话（三个场景共用的一步，官方应用顺序：订阅在前、指令在
     * 后）：设备只向「会话活跃」的控制端上报，该状态由第一条成功解密的
     * 加密指令置位（sessMngr 建会话不置位，见 docs/api.md 能力三）——发
     * 一条 switch 指令，等设备侧日志出现 sess active（确定性就绪信号，
     * 不靠估时）。
     *
     * 指令载荷取字符状态数组形状（载荷对齐结论，
     * docs/contracts/unpair-command.md §2）：PUT 成功后设备回读并把开关
     * 新状态上报给会话活跃的控制端（官方反馈环）——助手把这条回读也等
     * 齐再返回，激活产物确定性落账，后续「静默/按服务过滤」的断言不会与
     * 它赛跑；收到回读本身也是会话活跃的又一证明（设备只向活跃端上报）。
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
            << "激活指令的开关状态回读上报未到达（官方反馈环）；实例日志末尾：\n"
            << camera_->LogTail(5000);
    }
};

/*
 * 场景一：虚拟摄像头上报「有人经过」，订阅的观察者收到事件与
 * 来源设备标识，线形状符合两项目共用的事件定义文档（services 信封、
 * cust.detection 服务、cust.personPassed 事件类型、唯一 eventId、毫秒时间戳、
 * 协议注入的 seq）。激活指令的开关回读上报（助手内已等齐）也一并落账，
 * 「有人经过」按服务 sid 过滤断言。
 */
TEST_F(EventE2eTest, PersonPassedEventIsDeliveredWithSourceDeviceAndContractShape)
{
    auto issuer = std::make_shared<RecordingDefaultIssuer>();
    SetCredentialIssuer(issuer);
    InitInitialized();
    DeviceManager manager;

    DeviceInfo device;
    const std::shared_ptr<ConnectSession> session =
        PairAndConnect(manager, issuer, "VC-P05-110101", &device);
    ASSERT_NE(nullptr, session);

    auto observer = std::make_shared<CollectingEventObserver>();
    SubscribeAndActivate(session, observer);

    ASSERT_TRUE(camera_->SendLine("person")) << "触发上报失败（实例已退出？）";

    ASSERT_TRUE(observer->WaitForSid(kPersonServiceId, 30))
        << "30 秒内未收到事件；实例日志末尾：\n" << camera_->LogTail(5000);
    const auto events = observer->RecordsOfSid(kPersonServiceId);
    ASSERT_EQ(1u, events.size()) << "「有人经过」应恰好一条";
    EXPECT_EQ(device.udid, events[0].udid) << "回调应携带来源设备标识（udid）";
    EXPECT_EQ(kEventNameDataReport, events[0].eventName);

    /* 线形状按事件定义文档逐字段断言（值是独立字面值，不重算实现）。 */
    const std::string& data = events[0].data;
    EXPECT_NE(std::string::npos, data.find("\"services\":["))
        << "应以 services 数组信封承载，实际：" << data;
    EXPECT_NE(std::string::npos, data.find("\"sid\":\"" + std::string(kPersonServiceId) + "\""))
        << "应携带事件服务 sid，实际：" << data;
    EXPECT_NE(std::string::npos, data.find("\"eventType\":\"" + std::string(kPersonEventType) + "\""))
        << "应携带事件类型标识，实际：" << data;
    const std::string eventId = JsonStringValue(data, "eventId");
    EXPECT_TRUE(IsLowerHexOf(eventId, kPersonEventIdLen))
        << "eventId 应为 24 字符 hex 的唯一实例标识，实际：" << eventId;
    const int64_t timestamp = JsonNumberValue(data, "timestamp");
    /* 毫秒级 epoch：> 1e12（该阈值即 2001 年，秒级时间戳过不了这一关）。 */
    EXPECT_GT(timestamp, 1000000000000LL) << "应携带毫秒时间戳，实际：" << data;
    const int64_t seq = JsonNumberValue(data, "seq");
    EXPECT_GE(seq, 0) << "协议应注入传输序列号，实际：" << data;
}

/*
 * 场景二：短时间内连续 50 次上报，全部按顺序收到，不丢失、不崩溃。
 * 连发是设备侧 stdin 行协议 burst <N>（无间隔背靠背），传输层逐条 CON POST；
 * 顺序以线上的 seq 字段核对（协议层保证按到达顺序回调，seq 单调递增）。
 * 记录总数 = 激活指令的开关回读 1 条 + 事件 50 条（回读先于事件，同一发送
 * 计数器），seq 严格递增的断言覆盖全部记录。
 */
TEST_F(EventE2eTest, BurstReportsAreAllReceivedInOrderWithoutLoss)
{
    constexpr size_t kBurstCount = 50;

    auto issuer = std::make_shared<RecordingDefaultIssuer>();
    SetCredentialIssuer(issuer);
    InitInitialized();
    DeviceManager manager;

    DeviceInfo device;
    const std::shared_ptr<ConnectSession> session =
        PairAndConnect(manager, issuer, "VC-P05-120201", &device);
    ASSERT_NE(nullptr, session);

    auto observer = std::make_shared<CollectingEventObserver>();
    SubscribeAndActivate(session, observer);

    ASSERT_TRUE(camera_->SendLine("burst " + std::to_string(kBurstCount)))
        << "触发连发失败（实例已退出？）";

    ASSERT_TRUE(observer->WaitForCount(kBurstCount + 1, 30))
        << "30 秒内未收齐 " << kBurstCount << " 条事件；实例日志末尾：\n"
        << camera_->LogTail(5000);
    /* 静默一拍再取快照，确认没有多余的第 51 条（重复投递也算丢失语义的反面）。 */
    ASSERT_TRUE(observer->SilenceFor(3));
    const auto records = observer->Records();
    ASSERT_EQ(kBurstCount + 1, records.size());

    /* 「不崩溃」：连发后实例仍存活。 */
    EXPECT_TRUE(camera_->IsAlive()) << "连发后虚拟摄像头进程不应退出";

    int64_t lastSeq = -1;
    for (size_t i = 0; i < records.size(); ++i) {
        const int64_t seq = JsonNumberValue(records[i].data, "seq");
        EXPECT_GT(seq, lastSeq) << "第 " << i << " 条的 seq 应严格递增（前值 " << lastSeq
                                << "），实际：" << records[i].data;
        lastSeq = seq;
    }

    std::vector<std::string> eventIds;
    const auto events = observer->RecordsOfSid(kPersonServiceId);
    ASSERT_EQ(kBurstCount, events.size()) << "「有人经过」应恰好 50 条";
    for (size_t i = 0; i < events.size(); ++i) {
        EXPECT_EQ(device.udid, events[i].udid) << "第 " << i << " 条的来源设备标识错误";
        EXPECT_EQ(kEventNameDataReport, events[i].eventName) << "第 " << i << " 条的事件名错误";
        EXPECT_NE(std::string::npos,
            events[i].data.find("\"sid\":\"" + std::string(kPersonServiceId) + "\""))
            << "第 " << i << " 条应携带事件服务 sid，实际：" << events[i].data;
        EXPECT_NE(std::string::npos,
            events[i].data.find("\"eventType\":\"" + std::string(kPersonEventType) + "\""))
            << "第 " << i << " 条应携带事件类型标识，实际：" << events[i].data;
        eventIds.push_back(JsonStringValue(events[i].data, "eventId"));
    }
    /* 「eventId 每次上报唯一」：50 条之间互不相同。 */
    std::sort(eventIds.begin(), eventIds.end());
    EXPECT_EQ(eventIds.end(), std::adjacent_find(eventIds.begin(), eventIds.end()))
        << "连发的事件实例标识应互不相同";
}

/*
 * 场景三：未配对设备的上报被忽略——第二台从未配对的虚拟摄像头
 * 触发上报，已订阅的观察者保持静默（设备侧无会话客户端，上报根本不上网线；
 * 控制端的来源映射/会话解密是第二道闸，见 docs/api.md）。随后触发已配对
 * 设备作为阳性对照，证明静默不是链路坏了。
 */
TEST_F(EventE2eTest, ReportsFromUnpairedDeviceAreIgnored)
{
    auto issuer = std::make_shared<RecordingDefaultIssuer>();
    SetCredentialIssuer(issuer);
    InitInitialized();
    DeviceManager manager;

    /* 两台并排：pairedSn 将被配对，unpairedSn 从未与任何控制端配对。 */
    const std::string pairedSn = "VC-P05-130301";
    const std::string unpairedSn = "VC-P05-130302";

    DeviceInfo device;
    const std::shared_ptr<ConnectSession> session =
        PairAndConnect(manager, issuer, pairedSn, &device);
    ASSERT_NE(nullptr, session);

    auto observer = std::make_shared<CollectingEventObserver>();
    SubscribeAndActivate(session, observer);

    /* 未配对的第二台：同一 prodId、独立 sn 与数据目录。 */
    auto unpaired = std::make_unique<VirtualCameraInstance>(VirtualCameraBinaryPath(), unpairedSn,
        "00414", tempDir_->Path() + "/vc-unpaired/data", tempDir_->Path() + "/vc-unpaired/vc.log");
    if (!unpaired->WaitReady(30)) {
        ADD_FAILURE() << "第二台（未配对）虚拟摄像头未就绪：" << unpaired->SpawnError()
                      << "\n实例日志末尾：\n" << unpaired->LogTail();
        return;
    }

    ASSERT_TRUE(unpaired->SendLine("person")) << "未配对设备的触发失败（实例退出？）";
    ASSERT_TRUE(unpaired->SendLine("burst 5")) << "未配对设备的连发触发失败";
    EXPECT_TRUE(observer->SilenceFor(5))
        << "未配对设备的上报不应到达观察者；已收到的记录：\n"
        << [&observer]() {
               std::string dump;
               for (const auto& record : observer->Records()) {
                   dump += record.udid + " " + record.data + "\n";
               }
               return dump.empty() ? std::string("(无)") : dump;
           }();

    /* 阳性对照：已配对设备触发一次，观察者应立即收到（证明静默是忽略而非断链）。 */
    ASSERT_TRUE(camera_->SendLine("person")) << "已配对设备的触发失败（实例退出？）";
    ASSERT_TRUE(observer->WaitForSid(kPersonServiceId, 30))
        << "阳性对照失败：已配对设备的上报未到达；实例日志末尾：\n" << camera_->LogTail(5000);
    const auto events = observer->RecordsOfSid(kPersonServiceId);
    ASSERT_EQ(1u, events.size());
    EXPECT_EQ(device.udid, events[0].udid);
}

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS
