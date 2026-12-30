/*
 * 设备管理编排的端到端测试：对端是真实的虚拟摄像头进程，只经 DeviceController 的公开
 * 接口操作（配对后在线、有人经过、离线与恢复、移除与重配）。
 * 台架（起虚拟摄像头、起设备管理、配对到在线）在 controller_e2e_fixture.h 里。
 * 时间间隔都调短，各用例 10～60 秒量级。
 */

#include "controller_e2e_fixture.h"
#include "paired_device_store.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <signal.h>

namespace OneConnectApp {
namespace {

using namespace testutil;
using namespace std::chrono_literals;

/* 配对后设备进入已接入列表并在线；有人经过经事件送出；凭据落进记录文件。 */
TEST_F(DeviceControllerE2eTest, PairedDeviceIsOnlineAndReportsPersonPassed)
{
    StartCamera();
    StartController();
    const std::string udid = WaitCameraDiscovered(60);
    ASSERT_FALSE(udid.empty()) << controller_->SnapshotJson();
    EXPECT_TRUE(SnapshotNow().pairedUdids.empty());

    controller_->Pair(udid);

    ASSERT_TRUE(WaitState(udid, "online", 60s)) << controller_->SnapshotJson();
    const Snapshot afterPair = SnapshotNow();
    EXPECT_EQ(0, std::count(afterPair.discoveredUdids.begin(), afterPair.discoveredUdids.end(), udid))
        << "已接入的设备不应再列在可发现列表里";

    ASSERT_TRUE(camera_->SendLine("person")) << "向虚拟摄像头注入「有人经过」失败";

    const std::string event = events_->WaitFor([](const cJSON* root) {
        return JsonStringField(root, "type") == "personPassed";
    }, 15s);
    ASSERT_FALSE(event.empty()) << "有人经过事件没有到达控制中枢侧；收到的事件：\n" << events_->Dump()
                                 << "\n虚拟摄像头日志末尾：\n" << camera_->LogTail();
    JsonPtr parsed = JsonParse(event);
    EXPECT_EQ(udid, JsonStringField(parsed.get(), "udid"));
    EXPECT_FALSE(JsonStringField(parsed.get(), "eventId").empty());

    PairedDeviceStore store(StorePath());
    std::vector<PairedDevice> records;
    ASSERT_TRUE(store.Load(records));
    ASSERT_EQ(1u, records.size());
    EXPECT_EQ(udid, records[0].udid);
    EXPECT_FALSE(records[0].authCode.empty());
    EXPECT_EQ(kCameraMaskedSn, records[0].deviceSn);
}

/* 移除：设备确认解除配对并回到未配对状态；控制中枢侧记录删除；重新扫描后设备出现在
 * 可发现列表、不在已接入列表；重新配对可恢复。 */
TEST_F(DeviceControllerE2eTest, RemovedDeviceIsUnpairedAndCanBePairedAgain)
{
    StartCamera();
    StartController();
    const std::string udid = PairToOnline();
    ASSERT_FALSE(udid.empty());

    controller_->Remove(udid);

    const std::string removed = events_->WaitFor([](const cJSON* root) {
        return JsonStringField(root, "type") == "removed";
    }, 15s);
    ASSERT_FALSE(removed.empty()) << "没有收到移除完成事件";
    JsonPtr parsed = JsonParse(removed);
    EXPECT_EQ(udid, JsonStringField(parsed.get(), "udid"));
    EXPECT_TRUE(BoolField(parsed.get(), "deviceConfirmed")) << "设备在线时移除，应等到设备确认";

    EXPECT_TRUE(SnapshotNow().pairedUdids.empty());
    std::vector<PairedDevice> records;
    ASSERT_TRUE(PairedDeviceStore(StorePath()).Load(records));
    EXPECT_TRUE(records.empty());

    /* 虚拟摄像头收到解除配对后恢复出厂，以进程退出模拟重启；数据目录不变。 */
    ASSERT_TRUE(camera_->WaitExited(30)) << "虚拟摄像头没有在解除配对后退出：\n" << camera_->LogTail();
    camera_.reset();
    StartCamera();
    ASSERT_TRUE(camera_->WaitReady(30)) << camera_->LogTail();

    /* 移除后重新扫描，等这一轮结束再断言：可发现列表里的这一条必须来自移除之后的扫描。 */
    const std::size_t scansBefore = events_->Count("scanFinished");
    controller_->StartScan();
    EXPECT_TRUE(events_->WaitForCount("scanFinished", scansBefore + 1, 60s)) << "重新扫描没有结束";
    const Snapshot afterRescan = SnapshotNow();
    EXPECT_EQ(1u, afterRescan.discoveredSnByUdid.count(udid))
        << "移除后重新扫描，设备应出现在可发现列表里：\n" << controller_->SnapshotJson();
    EXPECT_TRUE(SnapshotNow().pairedUdids.empty()) << "移除后设备不应出现在已接入列表里";

    controller_->Pair(udid);
    EXPECT_TRUE(WaitState(udid, "online", 60s)) << "重新配对后应恢复在线：\n" << controller_->SnapshotJson();
}

/* 设备掉线后列表显示离线；设备回来后自动恢复在线。 */
TEST_F(DeviceControllerE2eTest, DeviceGoingAwayShowsOfflineAndComingBackShowsOnline)
{
    StartCamera();
    StartController();
    const std::string udid = PairToOnline();
    ASSERT_FALSE(udid.empty());

    camera_->Stop(); /* 模拟设备断电：数据目录不变，设备仍是已配对状态 */

    EXPECT_TRUE(WaitState(udid, "offline", 20s))
        << "设备停止应答后应显示离线（探活周期 + 等回读时间）：\n" << controller_->SnapshotJson();
    EXPECT_EQ(1u, SnapshotNow().pairedUdids.size()) << "离线的设备仍留在已接入列表里";

    camera_.reset();
    StartCamera();

    EXPECT_TRUE(WaitState(udid, "online", 60s)) << "设备回来后应自动恢复在线：\n" << controller_->SnapshotJson();
}

/* 设备离线时移除不必等设备：直接删除控制中枢侧记录，并说明设备未确认。 */
TEST_F(DeviceControllerE2eTest, OfflineDeviceIsRemovedWithoutWaitingForIt)
{
    StartCamera();
    StartController();
    const std::string udid = PairToOnline();
    ASSERT_FALSE(udid.empty());
    camera_->Stop();
    ASSERT_TRUE(WaitState(udid, "offline", 20s)) << controller_->SnapshotJson();

    controller_->Remove(udid);

    const std::string removed = events_->WaitFor([](const cJSON* root) {
        return JsonStringField(root, "type") == "removed";
    }, 5s);
    ASSERT_FALSE(removed.empty()) << "离线设备的移除应立即完成；收到的事件：\n" << events_->Dump()
                                   << "\n快照：" << controller_->SnapshotJson();
    JsonPtr parsed = JsonParse(removed);
    EXPECT_FALSE(BoolField(parsed.get(), "deviceConfirmed"));
    EXPECT_TRUE(SnapshotNow().pairedUdids.empty());
    std::vector<PairedDevice> records;
    ASSERT_TRUE(PairedDeviceStore(StorePath()).Load(records));
    EXPECT_TRUE(records.empty());
}

/* 两个线程同时请求重新扫描（上板时启动那一刻就会发生：界面线程发起第一轮扫描，
 * 定时线程发现有离线设备也想发起一轮），扫描不能就此卡住——之后仍要收到扫描
 * 收尾，设备仍能恢复在线。 */
TEST_F(DeviceControllerE2eTest, OverlappingScanRequestsDoNotStallScanning)
{
    StartCamera();
    StartController();
    const std::string udid = PairToOnline();
    ASSERT_FALSE(udid.empty());

    camera_->Stop();
    ASSERT_TRUE(WaitState(udid, "offline", 20s)) << controller_->SnapshotJson();
    camera_.reset();
    StartCamera();

    const std::size_t scansBefore = events_->Count("scanFinished");
    RescanFromTwoThreads(5);

    EXPECT_TRUE(events_->WaitForCount("scanFinished", scansBefore + 1, 90s))
        << "重叠的重新扫描之后再没有收到扫描收尾：\n" << controller_->SnapshotJson();
    EXPECT_TRUE(WaitState(udid, "online", 60s)) << "扫描卡住后设备无法恢复在线：\n"
                                                 << controller_->SnapshotJson();
}

/* 扫描进行中就销毁设备管理（例如用户在扫描时退出了页面）：协议核心停止扫描时并不等
 * 它的线程退出，晚到的发现结果仍会交给回调，回调不得再碰已销毁的对象。本用例在
 * AddressSanitizer 下构建运行才有判别力（普通构建下越界访问未必显现）。 */
TEST_F(DeviceControllerE2eTest, DestroyingWhileAScanIsRunningIsSafe)
{
    StartCamera();
    /* 在一轮扫描的不同时刻销毁（发现结果陆续到达的那几秒），每次销毁后留出时间让
     * 晚到的回调到达。 */
    for (int round = 1; round <= 6; ++round) {
        StartController();
        std::this_thread::sleep_for(300ms * round);
        controller_.reset();
        std::this_thread::sleep_for(3s);
    }
    /* 再销毁一次，并确保有一条发现应答在销毁之后才到（做法见下一个用例）。 */
    StartController();
    ASSERT_TRUE(events_->WaitForCount("scanFinished", 1, 60s)) << events_->Dump();
    const pid_t cameraPid = camera_->Pid();
    ASSERT_GT(cameraPid, 0);
    ASSERT_EQ(0, kill(cameraPid, SIGSTOP));
    controller_->StartScan();
    std::this_thread::sleep_for(500ms);
    controller_.reset();
    ASSERT_EQ(0, kill(cameraPid, SIGCONT));
    std::this_thread::sleep_for(6s);
    SUCCEED();
}

/* 发现请求发出之后设备管理才停止，设备随后才应答：协议核心的扫描线程并不随「停止扫描」
 * 退出，仍会把这条应答交给回调。停止之后的回调不得再改动设备管理的状态。
 * 让应答迟到的方法是先暂停摄像头进程（它收到的发现请求要等恢复之后才应答）。没有回调
 * 闸门时本用例的断言失败：停止之后，可发现列表又被填上了设备。 */
TEST_F(DeviceControllerE2eTest, DiscoveryAnswerArrivingAfterStopIsIgnored)
{
    StartCamera();
    StartController();
    const std::string udid = WaitCameraDiscovered(30);
    ASSERT_NE("", udid);
    /* 等首轮扫描结束：扫描进行中时协议核心不受理新的扫描请求 */
    ASSERT_TRUE(events_->WaitForCount("scanFinished", 1, 60s)) << events_->Dump();
    const pid_t cameraPid = camera_->Pid();
    ASSERT_GT(cameraPid, 0);
    ASSERT_EQ(0, kill(cameraPid, SIGSTOP));
    controller_->StartScan(); /* 这一轮扫描开始时清空了可发现列表，发现请求已经发出 */
    std::this_thread::sleep_for(500ms);
    controller_->Stop();
    ASSERT_EQ(0, kill(cameraPid, SIGCONT)); /* 设备现在应答 */
    std::this_thread::sleep_for(6s);
    EXPECT_TRUE(SnapshotNow().discoveredUdids.empty()) << controller_->SnapshotJson();
}

/* 在线设备只是没被一轮扫描发现（例如发现请求的组播应答丢了），而探活的回读照常收到时，
 * 它仍然在线：在线与否只由探活判定，不能因为一轮没扫到就判离线、拆掉会话。
 * 做法：把探活周期放宽（设备暂停期间不会有探活超时），暂停虚拟摄像头进程，让它应不了
 * 这一轮扫描的全部发现请求，等这一轮扫描结束后再恢复。 */
TEST_F(DeviceControllerE2eTest, OnlineDeviceMissedByAScanStaysOnline)
{
    ControllerTiming timing = FastTiming();
    timing.probeInterval = 90s;
    StartCamera();
    StartController(timing);
    const std::string udid = PairToOnline();
    ASSERT_FALSE(udid.empty());
    ASSERT_TRUE(events_->WaitForCount("scanFinished", 1, 60s)) << events_->Dump();
    const pid_t cameraPid = camera_->Pid();
    ASSERT_GT(cameraPid, 0);
    ASSERT_EQ(0, kill(cameraPid, SIGSTOP));
    const std::size_t scansBefore = events_->Count("scanFinished");
    controller_->StartScan();
    const bool finished = events_->WaitForCount("scanFinished", scansBefore + 1, 90s);
    ASSERT_EQ(0, kill(cameraPid, SIGCONT));
    ASSERT_TRUE(finished) << events_->Dump();
    EXPECT_EQ("online", SnapshotNow().stateByUdid[udid]) << controller_->SnapshotJson();
}

/* 摄像头短暂不应答之后恢复，设备始终显示在线。台架上控制中枢到摄像头的方向会
 * 短暂丢失几秒，一次探活落进去并不代表设备断开了。做法：暂停虚拟摄像头进程，让它不应答。
 * 暂停的时间要比协议核心等应答的时间（3 秒）长：探活以失败结束，协议核心随即作废会话
 * （`COAP_SESSION_DIAG … invalidate local session`），和控制中枢上自然丢失时一样。会话已经
 * 作废，重发探活会被协议核心拒绝，所以这里要做的是重新连接。
 *
 * 探活周期 3 秒、等回读 3 秒、协议核心等应答 3 秒、两次重新连接的间隔 5 秒。设 t 为暂停
 * 开始后那次探活发出的时刻，t 不超过 3 秒：
 *   - t + 3 秒协议核心报失败，同时第一次超时，随即重新连接。t + 3 秒不超过 6 秒，所以
 *     这一切发生在摄像头恢复应答（第 7 秒）之前，协议核心一定报了失败、作废了会话。
 *   - 摄像头恢复之前发出的那次连接，要么在恢复之后等到应答而成功，要么在 t + 6 秒失败。
 *     失败后的第二次连接不早于 t + 8 秒（第一次超时后 5 秒），这时摄像头已经恢复应答。
 *   - 所以设备始终在线。观察 20 秒，覆盖到不重新连接时被判离线的时刻（最迟 t + 8 秒）。
 * 重新连接之后，摄像头的上报又要能送到：作废会话时协议核心一并退订了上报。 */
TEST_F(DeviceControllerE2eTest, DeviceMissingOneProbeReconnectsWithoutGoingOffline)
{
    StartCamera();
    StartController();
    const std::string udid = PairToOnline();
    ASSERT_FALSE(udid.empty());

    const pid_t cameraPid = camera_->Pid();
    ASSERT_GT(cameraPid, 0);
    ASSERT_EQ(0, kill(cameraPid, SIGSTOP));
    const auto pausedAt = std::chrono::steady_clock::now();
    std::this_thread::sleep_until(pausedAt + 7s);
    ASSERT_EQ(0, kill(cameraPid, SIGCONT));

    bool sawOffline = false;
    while (std::chrono::steady_clock::now() - pausedAt < 20s) {
        sawOffline = sawOffline || SnapshotNow().stateByUdid[udid] == "offline";
        std::this_thread::sleep_for(100ms);
    }
    EXPECT_FALSE(sawOffline) << "一次探活没有回读，设备就被判了离线：\n"
                             << "快照：" << controller_->SnapshotJson() << "\n收到的事件：\n"
                             << events_->Dump();
    EXPECT_EQ("online", SnapshotNow().stateByUdid[udid]) << controller_->SnapshotJson();

    ASSERT_TRUE(camera_->SendLine("person")) << "向虚拟摄像头注入「有人经过」失败";
    const std::string event = events_->WaitFor([](const cJSON* root) {
        return JsonStringField(root, "type") == "personPassed";
    }, 15s);
    EXPECT_FALSE(event.empty()) << "重新连接之后，摄像头的上报没有送到：\n" << events_->Dump();
}

/* 摄像头一直不应答：两次重新连接都没有等到回读，才判离线；判离线之前设备仍
 * 显示在线，摄像头恢复应答后自动恢复在线。做法：一直暂停虚拟摄像头进程，直到看到离线。
 * 按时间间隔推算（探活周期 3 秒、等回读 3 秒、协议核心等应答 3 秒、两次重新连接的间隔
 * 2 秒；t 为暂停开始后那次探活发出的时刻，不超过 3 秒）：t + 3 秒第一次超时并重新连接，
 * t + 6 秒这次连接失败，随即第二次连接，t + 9 秒也失败，这时判离线。所以 6.5 秒时不应是
 * 离线，12 秒之前应当离线。 */
TEST_F(DeviceControllerE2eTest, DeviceStayingSilentIsDeclaredOfflineAfterTwoReconnects)
{
    ControllerTiming timing = FastTiming();
    timing.reconnectDelay = 2s;
    StartCamera();
    StartController(timing);
    const std::string udid = PairToOnline();
    ASSERT_FALSE(udid.empty());

    const pid_t cameraPid = camera_->Pid();
    ASSERT_GT(cameraPid, 0);
    ASSERT_EQ(0, kill(cameraPid, SIGSTOP));
    const auto pausedAt = std::chrono::steady_clock::now();

    std::this_thread::sleep_until(pausedAt + 6500ms);
    EXPECT_EQ("online", SnapshotNow().stateByUdid[udid])
        << "只错过一次探活，设备就被判了离线：\n"
        << "快照：" << controller_->SnapshotJson() << "\n收到的事件：\n"
        << events_->Dump();
    EXPECT_TRUE(WaitState(udid, "offline", 9s))
        << "两次重新连接都没有等到回读，应判为离线：\n"
        << "快照：" << controller_->SnapshotJson() << "\n收到的事件：\n"
        << events_->Dump();

    ASSERT_EQ(0, kill(cameraPid, SIGCONT));
    EXPECT_TRUE(WaitState(udid, "online", 60s)) << "设备恢复应答后应自动恢复在线：\n" << controller_->SnapshotJson();
}

} // namespace
} // namespace OneConnectApp
