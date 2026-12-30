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
 * 「配对 → 会话」e2e 场景的共享基座（「配对建会话」整段与事件观察者，
 * 由各场景的测试文件共用）：配对/连接的等待器、记录
 * 型默认签发方、记录型事件观察者，以及「起虚拟摄像头 → 扫描 → PIN 配对 →
 * 凭据建会话」的通用步骤。使用方：pairing_e2e_test.cpp（配对本身）、
 * event_e2e_test.cpp（配好对后订阅事件）、unpair_e2e_test.cpp（解除配对）。
 */

#ifndef ONECONNECT_TESTS_PUBLIC_E2E_PAIRING_FIXTURE_H
#define ONECONNECT_TESTS_PUBLIC_E2E_PAIRING_FIXTURE_H

#include "e2e_camera_fixture.h"

namespace OHOS {
namespace IotcManagement {
namespace tests {

/* 记录型默认签发方：出证后留一份，测试据此断言「交付的就是签发的」。 */
class RecordingDefaultIssuer : public LocalCredentialIssuer {
public:
    bool IssueCredential(const DeviceInfo& device, AuthInfo& credential) override
    {
        if (!LocalCredentialIssuer::IssueCredential(device, credential)) {
            return false;
        }
        issued_ = credential;
        return true;
    }

    const AuthInfo& Issued() const { return issued_; }

private:
    AuthInfo issued_;
};

/* 等待配对（ConfigureNetwork）的最终结果，同时按序记录进度回调。 */
class PairResultWaiter {
public:
    std::shared_ptr<BaseCallbackImpl> AsCallback()
    {
        auto impl = std::make_shared<BaseCallbackImpl>();
        impl->onResultFunc = [this](int32_t code, const std::string& data, const std::string& msg) {
            std::lock_guard<std::mutex> lock(mutex_);
            if (code == err::kFinish) {
                progress_.push_back(data);
            } else {
                done_ = true;
                finalCode_ = code;
                finalMsg_ = msg;
            }
            cv_.notify_all();
        };
        return impl;
    }

    bool WaitFinal(int timeoutSec)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        return cv_.wait_for(lock, std::chrono::seconds(timeoutSec), [this] { return done_; });
    }

    int32_t FinalCode() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return finalCode_;
    }

    const std::string FinalMsg() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return finalMsg_;
    }

    /* 进度回调的 data 按序快照（仅 kFinish 码的）。 */
    std::vector<std::string> Progress() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return progress_;
    }

private:
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    bool done_ = false;
    int32_t finalCode_ = -1;
    std::string finalMsg_;
    std::vector<std::string> progress_;
};

/* 等待连接（ConnectDevice）的结果；成功时留存会话对象（订阅事件
 * 需要拿到 ConnectSession 本体）。 */
class ConnectResultWaiter {
public:
    class Callback : public DeviceConnectCallback {
    public:
        explicit Callback(ConnectResultWaiter* waiter) : waiter_(waiter) {}

        void OnDeviceConnect(std::shared_ptr<ConnectSession> session) override
        {
            waiter_->Done(err::kSuccess, "connected", session);
        }

        void OnFailure(int32_t errorCode, const std::string& msg) override
        {
            waiter_->Done(errorCode, msg, nullptr);
        }

    private:
        ConnectResultWaiter* waiter_;
    };

    bool Wait(int timeoutSec, int32_t* code, std::string* msg)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        if (!cv_.wait_for(lock, std::chrono::seconds(timeoutSec), [this] { return done_; })) {
            return false;
        }
        *code = code_;
        *msg = msg_;
        return true;
    }

    std::shared_ptr<ConnectSession> Session() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return session_;
    }

private:
    void Done(int32_t code, const std::string& msg, std::shared_ptr<ConnectSession> session)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        done_ = true;
        code_ = code;
        msg_ = msg;
        session_ = session;
        cv_.notify_all();
    }

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    bool done_ = false;
    int32_t code_ = -1;
    std::string msg_;
    std::shared_ptr<ConnectSession> session_;
};

/*
 * 记录并等待事件回调的观察者（OnEvent 在协议核心的接收线程上被调；
 * 由 event_e2e_test.cpp 上移共用）。各服务的状态上报共用
 * OnEvent（事件名恒 onDeviceDataChanged），按 data 里的服务 sid 区分——
 * 等特定服务的上报用 WaitForSid/RecordsOfSid，不要数总数。
 */
class CollectingEventObserver : public EventObserver {
public:
    struct EventRecord {
        std::string udid;
        std::string eventName;
        std::string data;
    };

    void OnEvent(const std::string& udid, const std::string& eventName,
        const std::string& data) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        records_.push_back({udid, eventName, data});
        cv_.notify_all();
    }

    bool WaitForCount(size_t count, int timeoutSec)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        return cv_.wait_for(lock, std::chrono::seconds(timeoutSec),
            [this, count]() { return records_.size() >= count; });
    }

    /* 等 data 含指定服务 sid 的上报到达（services 信封里的 "sid":"<sid>"）。 */
    bool WaitForSid(const std::string& sid, int timeoutSec)
    {
        const std::string needle = SidNeedle(sid);
        std::unique_lock<std::mutex> lock(mutex_);
        return cv_.wait_for(lock, std::chrono::seconds(timeoutSec),
            [this, &needle]() { return ContainsAnyRecord(needle); });
    }

    /*
     * 等一段「不应再有事件」的静默窗（未配对上报被忽略的断言用）。等待按
     * 截止时间收口（wait_for 的返回不可信——虚假唤醒与每次 OnEvent 的
     * notify 都会提前返回），窗内到达的事件照常入账，结束时比数量。
     */
    bool SilenceFor(int durationSec)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        const size_t before = records_.size();
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(durationSec);
        while (std::chrono::steady_clock::now() < deadline) {
            cv_.wait_until(lock, deadline);
        }
        return records_.size() == before;
    }

    std::vector<EventRecord> Records() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return records_;
    }

    /* data 含指定服务 sid 的记录快照（按到达顺序）。 */
    std::vector<EventRecord> RecordsOfSid(const std::string& sid) const
    {
        const std::string needle = SidNeedle(sid);
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<EventRecord> matched;
        for (const auto& record : records_) {
            if (record.data.find(needle) != std::string::npos) {
                matched.push_back(record);
            }
        }
        return matched;
    }

private:
    /* services 信封字段的匹配串（紧凑 JSON 输出的原样形状 "sid":"<sid>"）。 */
    static std::string SidNeedle(const std::string& sid)
    {
        return "\"sid\":\"" + sid + "\"";
    }

    bool ContainsAnyRecord(const std::string& needle) const
    {
        for (const auto& record : records_) {
            if (record.data.find(needle) != std::string::npos) {
                return true;
            }
        }
        return false;
    }

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<EventRecord> records_;
};

class PairingSessionE2eTest : public VirtualCameraE2eTest {
protected:
    /* 每个用例起一台自己的虚拟摄像头（sn 唯一），避免用例间串扰。 */
    std::unique_ptr<VirtualCameraInstance> StartVirtualCamera(const std::string& sn)
    {
        auto instance = std::make_unique<VirtualCameraInstance>(VirtualCameraBinaryPath(), sn,
            "00414", tempDir_->Path() + "/vc/data", tempDir_->Path() + "/vc/vc.log");
        if (!instance->WaitReady(30)) {
            ADD_FAILURE() << "虚拟摄像头未就绪：" << instance->SpawnError()
                          << "\n实例日志末尾：\n" << instance->LogTail();
            return nullptr;
        }
        return instance;
    }

    /* 扫描并等收尾；返回按 udid 去重后的设备列表。 */
    std::vector<DeviceInfo> ScanForDevices(DeviceManager& manager, int timeoutSec = 60)
    {
        auto callback = std::make_shared<WaitingScanCallback>();
        manager.StartScanDevice(ScanRequest(), callback);
        if (!callback->WaitFinished(timeoutSec)) {
            ADD_FAILURE() << "扫描未在限定时间内收尾：" << callback->ErrorMsg();
            return {};
        }
        manager.StopScanDevice();
        return callback->UniqueDevices();
    }

    /*
     * 只等发现**指定 sn** 的设备（不等收尾，配对不必等空窗走完），返回其记录。
     * 按 sn 选目标而不是取首条：网线上可能有非本测试的 OneConnect 设备
     * （并行的联调实例、真实摄像头），首条是谁取决于应答时序。
     * 应答里只有**脱敏后**的 sn（见 MaskedSnForDiscovery），匹配按折叠形态
     * 进行——实例 sn 的末三位互异是可区分的前提。
     */
    bool ScanFirstDevice(DeviceManager& manager, DeviceInfo* device, const std::string& sn,
        int timeoutSec = 60)
    {
        const std::string maskedSn = MaskedSnForDiscovery(sn);
        auto callback = std::make_shared<WaitingScanCallback>();
        manager.StartScanDevice(ScanRequest(), callback);
        const bool found = callback->WaitForDeviceSn(maskedSn, timeoutSec);
        manager.StopScanDevice();
        if (!found) {
            ADD_FAILURE() << "扫描未发现 sn=" << sn << "（应答内折叠形态 " << maskedSn
                          << "）的虚拟摄像头：" << callback->ErrorMsg();
            return false;
        }
        *device = callback->FirstOfSn(maskedSn);
        return true;
    }

    /* 按原始 udid 在重扫结果里找记录。
     *
     * 配对后重扫，同一台设备会从两个官方发现口各应答一次：LAN 应答带
     * sn/prodId 与已存的 devId（udid 仍是 prod-sn 派生、与配对前一致）；
     * 本地控应答只带凭据视角字段（devId/authCodeId/sessId，无 devInfo），
     * 其 udid 由 devId 派生、与前者不同。原始回调里因此是两条记录，协议
     * 缓存会按 devId 把它们合并成一台（UpdateIfBetterCandidate）；配对后
     * 的断言按配对前的原始 udid 找记录，两条记录都应携带已配的 devId。 */
    static const DeviceInfo* FindByUdid(const std::vector<DeviceInfo>& devices,
        const std::string& udid)
    {
        for (const auto& device : devices) {
            if (device.udid == udid) {
                return &device;
            }
        }
        return nullptr;
    }

    /* 以 PIN 发起配对（默认签发方已由用例装配），返回进度/结果的等待器。 */
    std::shared_ptr<PairResultWaiter> StartPairing(DeviceManager& manager,
        const DeviceInfo& device, const std::string& pin)
    {
        ConfigureNetworkRequest request;
        request.udid = device.udid;
        request.pinCode = pin;
        request.connectType = ScanProtocol::COAP;
        auto waiter = std::make_shared<PairResultWaiter>();
        manager.ConfigureNetwork(request, waiter->AsCallback());
        return waiter;
    }

    /* 以凭据建立会话（ConnectDeviceByAuth：sessMngr 注册），等待结果。 */
    std::shared_ptr<ConnectResultWaiter> StartConnect(DeviceManager& manager,
        const DeviceInfo& device, const AuthInfo& credential)
    {
        ConnectRequest request;
        request.udid = device.udid;
        request.connectType = ScanProtocol::COAP;
        request.authInfo = credential;
        auto waiter = std::make_shared<ConnectResultWaiter>();
        manager.ConnectDevice(request, std::make_shared<ConnectResultWaiter::Callback>(waiter.get()));
        return waiter;
    }

    /*
     * controller_cli 的位置：环境变量优先，默认构建目录（CMake 注入）。
     * 它是「另一台控制端 / 控制中枢重启后的新进程」的载体（解除配对的 e2e 也要借它的独立身份）。
     */
    static std::string ControllerCliBinaryPath()
    {
        const char* fromEnv = getenv("ONECONNECT_CONTROLLER_CLI");
        if (fromEnv != nullptr && fromEnv[0] != '\0') {
            return fromEnv;
        }
        return ONECONNECT_CONTROLLER_CLI_DEFAULT;
    }

    struct CliRunResult {
        int exitCode = -1;
        std::string output; // stdout+stderr 合流，行首 VC-CLI 的行供断言
    };

    /*
     * 起 controller_cli 并等它退出（超时杀掉，exitCode 记 -1）。kvRoot 留空
     * 用共享的 cli-kv（既有语义：同一「另一台控制端」身份）；传入独立目录
     * 即扮演全新身份（发现缓存/PUUID 全新，断言「设备对陌生控制端的可见
     * 状态」时用——如解除配对后 devId 应为空，不受本进程发现缓存污染）。
     */
    CliRunResult RunControllerCli(const std::vector<std::string>& optionArgs, int timeoutSec,
        const std::string& kvRoot = "")
    {
        const std::string cliPath = ControllerCliBinaryPath();
        struct stat st;
        if (stat(cliPath.c_str(), &st) != 0) {
            ADD_FAILURE() << "找不到 controller_cli: " << cliPath;
            return {-1, ""};
        }
        const std::string logPath =
            tempDir_->Path() + "/cli-" + std::to_string(++cliRunCounter_) + ".log";
        EnsureDirectories(tempDir_->Path());
        int logFd = open(logPath.c_str(), O_CREAT | O_WRONLY | O_TRUNC | O_APPEND, 0600);
        if (logFd < 0) {
            ADD_FAILURE() << "打开 CLI 日志文件失败: " << logPath;
            return {-1, ""};
        }

        std::vector<std::string> args;
        args.push_back(cliPath);
        args.push_back("--kv-root");
        args.push_back(kvRoot.empty() ? tempDir_->Path() + "/cli-kv" : kvRoot);
        args.insert(args.end(), optionArgs.begin(), optionArgs.end());
        std::vector<char*> argv;
        for (const auto& arg : args) {
            argv.push_back(const_cast<char*>(arg.c_str()));
        }
        argv.push_back(nullptr);

        pid_t pid = -1;
        posix_spawn_file_actions_t actions;
        (void)posix_spawn_file_actions_init(&actions);
        (void)posix_spawn_file_actions_adddup2(&actions, logFd, STDOUT_FILENO);
        (void)posix_spawn_file_actions_adddup2(&actions, logFd, STDERR_FILENO);
        (void)posix_spawn_file_actions_addclose(&actions, logFd);
        int rc = posix_spawn(&pid, cliPath.c_str(), &actions, nullptr, argv.data(), environ);
        (void)posix_spawn_file_actions_destroy(&actions);
        (void)close(logFd);
        if (rc != 0) {
            ADD_FAILURE() << "启动 controller_cli 失败: " << strerror(rc);
            return {-1, ""};
        }

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeoutSec);
        int status = 0;
        while (std::chrono::steady_clock::now() < deadline) {
            if (waitpid(pid, &status, WNOHANG) == pid) {
                CliRunResult result;
                result.exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
                result.output = ReadFileText(logPath);
                return result;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        (void)kill(pid, SIGKILL);
        (void)waitpid(pid, &status, 0);
        CliRunResult result;
        result.exitCode = -1;
        result.output = ReadFileText(logPath);
        return result;
    }

    /* 写凭据文件（controller_cli 的 --cred-in 格式）：模拟控制中枢应用侧的凭据保管。 */
    static void WriteCredentialFile(const std::string& path, const AuthInfo& credential)
    {
        std::ofstream file(path);
        file << "devId=" << credential.devId << "\n";
        file << "authCodeId=" << credential.authCodeId << "\n";
        file << "authCode=" << credential.authCode << "\n";
        file << "uidHash=" << credential.uidHash << "\n";
    }

    int cliRunCounter_ = 0;

    /*
     * 通用布置：起设备 →
     * 扫描 → PIN 配对（默认签发方）→ 重扫补 deviceId → 凭据建会话。会话经
     * 出参返回；任一步失败返回 nullptr（细节已记 ADD_FAILURE）。
     */
    std::shared_ptr<ConnectSession> PairAndConnect(DeviceManager& manager,
        const std::shared_ptr<RecordingDefaultIssuer>& issuer, const std::string& sn,
        DeviceInfo* outDevice = nullptr)
    {
        auto vc = StartVirtualCamera(sn);
        if (vc == nullptr) {
            return nullptr;
        }
        camera_ = std::move(vc);

        DeviceInfo device;
        if (!ScanFirstDevice(manager, &device, sn)) {
            return nullptr;
        }
        if (outDevice != nullptr) {
            *outDevice = device;
        }
        auto pairing = StartPairing(manager, device, "01234567");
        if (!pairing->WaitFinal(30) || pairing->FinalCode() != err::kSuccess) {
            ADD_FAILURE() << "配对未成功：" << pairing->FinalMsg();
            return nullptr;
        }

        const auto rescanned = ScanForDevices(manager);
        const DeviceInfo* physical = FindByUdid(rescanned, device.udid);
        if (physical == nullptr) {
            ADD_FAILURE() << "配对后重扫未找到设备";
            return nullptr;
        }
        auto connect = StartConnect(manager, *physical, issuer->Issued());
        int32_t code = -1;
        std::string msg;
        if (!connect->Wait(30, &code, &msg) || code != err::kSuccess) {
            ADD_FAILURE() << "会话建立失败：" << msg;
            return nullptr;
        }
        return connect->Session();
    }

    /* 布置里起的虚拟摄像头（触发上报/重启模拟用；U2 场景里被重启实例替换）。 */
    std::unique_ptr<VirtualCameraInstance> camera_;
};

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS

#endif // ONECONNECT_TESTS_PUBLIC_E2E_PAIRING_FIXTURE_H
