/*
 * 设备管理编排的端到端测试共用的台架：对端是真实的虚拟摄像头进程，只经 DeviceController 的
 * 公开接口操作。配对、解除配对等场景的测试用它，取图的测试也用它。
 *
 * 与协议核心的 e2e 一样，这里控制端与虚拟摄像头同在一台机器上：移除设备时先退订再断开，
 * 之后的重新配对才不会被控制端自己的事件监听截胡（api.md 能力三）。
 */

#ifndef ONECONNECT_APP_CONTROLLER_E2E_FIXTURE_H
#define ONECONNECT_APP_CONTROLLER_E2E_FIXTURE_H

#include "device_controller.h"
#include "e2e_camera_fixture.h"
#include "json_ptr.h"

#include <gtest/gtest.h>

#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace OneConnectApp::testutil {


using namespace std::chrono_literals;

using OHOS::IotcManagement::tests::TempDir;
using OHOS::IotcManagement::tests::VirtualCameraInstance;

constexpr const char* kCameraSn = "VC-P07-700901";
constexpr const char* kCameraMaskedSn = "VC-*901";

/* 虚拟摄像头的位置：环境变量 ONECONNECT_VC_BIN 优先（与协议核心的 e2e 相同的约定）。 */
inline std::string CameraBinaryPath()
{
    const char* fromEnv = getenv("ONECONNECT_VC_BIN");
    return (fromEnv != nullptr) ? fromEnv : ONECONNECT_VC_BIN_DEFAULT;
}

inline bool BoolField(const cJSON* object, const char* name)
{
    return cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(object, name)) != 0;
}

class EventLog {
public:
    void Add(const std::string& event)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        events_.push_back(event);
        cv_.notify_all();
    }

    /* 等第一条满足条件的事件并返回它；超时返回空串。 */
    std::string WaitFor(const std::function<bool(const cJSON*)>& match, std::chrono::milliseconds timeout)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait_for(lock, timeout, [&]() { return Find(match) < events_.size(); });
        const std::size_t index = Find(match);
        return index < events_.size() ? events_[index] : std::string();
    }

    /* 某类事件已收到的条数。 */
    std::size_t Count(const char* type) const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return CountLocked(type);
    }

    /* 等某类事件的条数达到 wanted。 */
    bool WaitForCount(const char* type, std::size_t wanted, std::chrono::milliseconds timeout)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait_for(lock, timeout, [&]() { return CountLocked(type) >= wanted; });
        return CountLocked(type) >= wanted;
    }

    /* 收到的事件一览（断言失败时附带，便于定位）。 */
    std::string Dump() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::string out;
        for (const std::string& event : events_) {
            out += event;
            out += '\n';
        }
        return out;
    }

private:
    std::size_t CountLocked(const char* type) const
    {
        std::size_t count = 0;
        for (const std::string& event : events_) {
            JsonPtr root = JsonParse(event);
            if (root != nullptr && JsonStringField(root.get(), "type") == type) {
                ++count;
            }
        }
        return count;
    }

    /* 第一条满足条件的事件下标；没有则为 events_.size()。只读：等待条件的谓词会被反复求值。 */
    std::size_t Find(const std::function<bool(const cJSON*)>& match) const
    {
        for (std::size_t i = 0; i < events_.size(); ++i) {
            JsonPtr root = JsonParse(events_[i]);
            if (root != nullptr && match(root.get())) {
                return i;
            }
        }
        return events_.size();
    }

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<std::string> events_;
};

struct Snapshot {
    std::vector<std::string> pairedUdids;
    std::map<std::string, std::string> stateByUdid; /* 已接入设备：udid → 状态 */
    std::vector<std::string> discoveredUdids;
    std::map<std::string, std::string> discoveredSnByUdid;
};

inline Snapshot ParseSnapshot(const std::string& json)
{
    Snapshot snapshot;
    JsonPtr root = JsonParse(json);
    if (root == nullptr) {
        return snapshot;
    }
    const cJSON* paired = cJSON_GetObjectItemCaseSensitive(root.get(), "paired");
    for (const cJSON* item = paired != nullptr ? paired->child : nullptr; item != nullptr; item = item->next) {
        snapshot.pairedUdids.push_back(JsonStringField(item, "udid"));
        snapshot.stateByUdid[JsonStringField(item, "udid")] = JsonStringField(item, "state");
    }
    const cJSON* discovered = cJSON_GetObjectItemCaseSensitive(root.get(), "discovered");
    for (const cJSON* item = discovered != nullptr ? discovered->child : nullptr; item != nullptr;
         item = item->next) {
        snapshot.discoveredUdids.push_back(JsonStringField(item, "udid"));
        snapshot.discoveredSnByUdid[JsonStringField(item, "udid")] = JsonStringField(item, "deviceSn");
    }
    return snapshot;
}

class DeviceControllerE2eTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        tempDir_ = std::make_unique<TempDir>();
        events_ = std::make_shared<EventLog>();
    }

    void TearDown() override
    {
        if (controller_ != nullptr) {
            controller_->Stop();
        }
        camera_.reset();
    }

    void StartCamera()
    {
        camera_ = std::make_unique<VirtualCameraInstance>(CameraBinaryPath(), kCameraSn, "00414",
            tempDir_->Path() + "/vc/data", tempDir_->Path() + "/vc/vc.log");
        ASSERT_TRUE(camera_->WaitReady(30)) << camera_->SpawnError() << "\n" << camera_->LogTail();
    }

    /* 测试里的时间间隔都调短，离线与恢复在几秒内就能观察到。 */
    static ControllerTiming FastTiming()
    {
        ControllerTiming timing;
        timing.probeInterval = 3s;
        timing.receiptTimeout = 3s;
        timing.recoverInterval = 2s;
        return timing;
    }

    void StartController(ControllerTiming timing = FastTiming())
    {
        ControllerOptions options;
        options.kvRootDir = tempDir_->Path() + "/kv";
        options.storePath = StorePath();
        options.pinCode = "01234567"; /* 虚拟摄像头的固定开发 PIN */
        options.timing = timing;
        controller_ = std::make_unique<DeviceController>();
        ASSERT_EQ(0, controller_->Start(options, [log = events_](const std::string& event) { log->Add(event); }));
    }

    std::string StorePath() const
    {
        return tempDir_->Path() + "/kv/paired-devices.json";
    }

    Snapshot SnapshotNow() const
    {
        return ParseSnapshot(controller_->SnapshotJson());
    }

    /* 等快照满足条件；超时返回false，断言消息里附带快照。 */
    bool WaitSnapshot(const std::function<bool(const Snapshot&)>& ready, std::chrono::milliseconds timeout)
    {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (std::chrono::steady_clock::now() < deadline) {
            if (ready(SnapshotNow())) {
                return true;
            }
            std::this_thread::sleep_for(100ms);
        }
        return ready(SnapshotNow());
    }

    /* 等本轮的虚拟摄像头出现在可发现列表里，返回它的设备标识。 */
    std::string WaitCameraDiscovered(int timeoutSec)
    {
        std::string udid;
        WaitSnapshot([&](const Snapshot& snapshot) {
            for (const auto& item : snapshot.discoveredSnByUdid) {
                if (item.second == kCameraMaskedSn) {
                    udid = item.first;
                    return true;
                }
            }
            return false;
        }, std::chrono::seconds(timeoutSec));
        return udid;
    }

    bool WaitState(const std::string& udid, const char* state, std::chrono::milliseconds timeout)
    {
        return WaitSnapshot([&](const Snapshot& snapshot) {
            const auto found = snapshot.stateByUdid.find(udid);
            return found != snapshot.stateByUdid.end() && found->second == state;
        }, timeout);
    }

    /* 两个线程同时请求重新扫描，重复 rounds 轮（扫描因此不断被打断、重叠）。 */
    void RescanFromTwoThreads(int rounds)
    {
        for (int round = 0; round < rounds; ++round) {
            std::thread first([this]() { controller_->StartScan(); });
            std::thread second([this]() { controller_->StartScan(); });
            first.join();
            second.join();
            std::this_thread::sleep_for(1500ms);
        }
    }

    /* 配对到在线，返回设备标识。 */
    std::string PairToOnline()
    {
        const std::string udid = WaitCameraDiscovered(60);
        EXPECT_FALSE(udid.empty()) << "虚拟摄像头没有出现在可发现列表里：\n" << controller_->SnapshotJson();
        if (udid.empty()) {
            return udid;
        }
        controller_->Pair(udid);
        EXPECT_TRUE(WaitState(udid, "online", 60s))
            << "配对后没有进入在线状态：\n" << controller_->SnapshotJson();
        return udid;
    }

    std::shared_ptr<EventLog> events_;
    std::unique_ptr<TempDir> tempDir_;
    std::unique_ptr<DeviceController> controller_;
    std::unique_ptr<VirtualCameraInstance> camera_;
};

} // namespace OneConnectApp::testutil

#endif // ONECONNECT_APP_CONTROLLER_E2E_FIXTURE_H
