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
 * e2e 测试（ctest 标签 e2e）的共享夹具：
 * - WaitingScanCallback：等待式的扫描回调（e2e 的应答在定时器线程上异步到）；
 * - VirtualCameraInstance：真实虚拟摄像头进程的守卫（起/等就绪/停）；
 * - VirtualCameraE2eTest：夹具基类（虚拟摄像头二进制的定位与存在性断言）。
 * 使用方：discovery_e2e_test.cpp（发现）、pairing_e2e_test.cpp（配对）。
 */

#ifndef ONECONNECT_TESTS_PUBLIC_E2E_CAMERA_FIXTURE_H
#define ONECONNECT_TESTS_PUBLIC_E2E_CAMERA_FIXTURE_H

#include "test_support.h"

#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

extern char** environ;

namespace OHOS {
namespace IotcManagement {
namespace tests {

/*
 * 等待式的扫描回调：e2e 场景里应答是异步的（扫描在定时器线程上跑），测试线程
 * 阻塞等待条件成立，而不是像快速回路那样依赖同步回调。
 */
class WaitingScanCallback : public DeviceScanCallback {
public:
    void OnDeviceDiscovered(const std::vector<DeviceInfo>& scanResult) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        devices_.insert(devices_.end(), scanResult.begin(), scanResult.end());
        cv_.notify_all();
    }

    void OnDeviceDiscoveryFinished() override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        finished_ = true;
        cv_.notify_all();
    }

    void OnFailure(int32_t errorCode, const std::string& msg) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        failed_ = true;
        errorCode_ = errorCode;
        errorMsg_ = msg;
        cv_.notify_all();
    }

    /* 等到「收尾或失败」任一发生；返回是否正常收尾（挂死超时也返回 false）。 */
    bool WaitFinished(int timeoutSec)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        bool done = cv_.wait_for(lock, std::chrono::seconds(timeoutSec),
            [this] { return finished_ || failed_; });
        return done && finished_;
    }

    /* 等到「发现任一设备或扫描收尾」；返回是否发现了设备。 */
    bool WaitDiscovered(int timeoutSec)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        bool done = cv_.wait_for(lock, std::chrono::seconds(timeoutSec),
            [this] { return !devices_.empty() || finished_ || failed_; });
        return done && !devices_.empty();
    }

    /*
     * 等到「发现指定 sn 的设备或扫描收尾/失败」。网线上可能出现非本测试的
     * OneConnect 设备（并行的联调实例、真实摄像头）：发现目标
     * 的判定必须按 sn 过滤，任一设备到达就返回会撞上外来设备。
     */
    bool WaitForDeviceSn(const std::string& sn, int timeoutSec)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        bool done = cv_.wait_for(lock, std::chrono::seconds(timeoutSec),
            [this, &sn]() { return HasDeviceSnLocked(sn) || finished_ || failed_; });
        return done && HasDeviceSnLocked(sn);
    }

    /* 等到「按 udid 去重后至少发现 count 台，或扫描收尾/失败」。一轮扫描会
     * 重试多次（5 轮、间隔 2 秒），个别轮次丢一个应答由后续轮次补上。 */
    bool WaitUntilDiscoveredCount(size_t count, int timeoutSec)
    {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait_for(lock, std::chrono::seconds(timeoutSec), [this, count] {
                if (finished_ || failed_) {
                    return true;
                }
                size_t unique = 0;
                std::vector<std::string> seen;
                for (const auto& device : devices_) {
                    if (std::find(seen.begin(), seen.end(), device.udid) == seen.end()) {
                        seen.push_back(device.udid);
                        ++unique;
                    }
                }
                return unique >= count;
            });
            if (failed_) {
                return false;
            }
        }
        return UniqueDevices().size() >= count;
    }

    /*
     * 按 udid 去重后的发现结果（保持首次出现的顺序）。NON 组播的应答有重传，
     * 同一设备在一轮扫描里被上报多次是官方链路的正常行为。
     */
    std::vector<DeviceInfo> UniqueDevices() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<DeviceInfo> unique;
        std::vector<std::string> seen;
        for (const auto& device : devices_) {
            if (std::find(seen.begin(), seen.end(), device.udid) != seen.end()) {
                continue;
            }
            seen.push_back(device.udid);
            unique.push_back(device);
        }
        return unique;
    }

    bool Failed() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return failed_;
    }

    int32_t ErrorCode() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return errorCode_;
    }

    const std::string ErrorMsg() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return errorMsg_;
    }

    bool HasDiscovered() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return !devices_.empty();
    }

    /* 是否已发现指定 sn 的设备（等待谓词与取结果共用同一判定）。 */
    bool HasDeviceSn(const std::string& sn) const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return HasDeviceSnLocked(sn);
    }

    /* 首个匹配 sn 的发现记录（未发现时为空结构）。 */
    DeviceInfo FirstOfSn(const std::string& sn) const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& device : devices_) {
            if (device.deviceSn == sn) {
                return device;
            }
        }
        return DeviceInfo();
    }

private:
    /*
     * 无锁版 sn 判定：**只供已持锁的调用方使用**（条件变量的等待谓词在持
     * 锁状态下执行——谓词里再 lock 同一把非递归互斥锁是自死锁）。公开的
     * HasDeviceSn 负责加锁后调它。
     */
    bool HasDeviceSnLocked(const std::string& sn) const
    {
        for (const auto& device : devices_) {
            if (device.deviceSn == sn) {
                return true;
            }
        }
        return false;
    }

private:
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<DeviceInfo> devices_;
    bool finished_ = false;
    bool failed_ = false;
    int32_t errorCode_ = 0;
    std::string errorMsg_;
};

inline std::string ReadFileText(const std::string& path)
{
    std::ifstream file(path);
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

/*
 * 发现应答里的 sn 按官方脱敏规则折叠（设备侧 dfx_anonymize.c 的
 * SN_ANONYMIZE_RULE，被替换区间折叠为一个 '*'）：
 *   len ∈ [1,5]  → "*"；len ∈ [6,12] → 前2+'*'+后2；len ≥ 13 → 前3+'*'+后3。
 * e2e 实例的 sn 取 ≥13 字符（前3后3规则，本套现取 13 字符形态）；各场景
 * sn 的**后三位**互异（两实例并排的场景里靠它区分），且避开 "001"——并行
 * 的外来实例默认 sn VC-2026-000001 折叠为 "VC-*001"，折叠相同则发现层
 * 无法区分（应答里只有脱敏 sn，配对前的其它字段区分不了实例）。
 * 规则的第二份副本在 controller_cli.cpp（MaskTargetSn：CLI 不链 gtest、
 * 不能引测试头），两处都注明对方与上游出处，改规则须双边同步。
 */
inline std::string MaskedSnForDiscovery(const std::string& sn)
{
    const size_t len = sn.size();
    if (len <= 5) {
        return "*";
    }
    if (len <= 12) {
        return sn.substr(0, 2) + "*" + sn.substr(len - 2);
    }
    return sn.substr(0, 3) + "*" + sn.substr(len - 3);
}

inline std::string TailOf(const std::string& text, size_t maxBytes)
{
    if (text.size() <= maxBytes) {
        return text;
    }
    return text.substr(text.size() - maxBytes);
}

/* 逐级建目录（mkdir -p 的等价物）：日志文件与数据目录的父目录要先存在。 */
inline void EnsureDirectories(const std::string& dir)
{
    std::string path = dir;
    for (size_t i = 1; i < path.size(); ++i) {
        if (path[i] != '/') {
            continue;
        }
        std::string prefix = path.substr(0, i);
        if (mkdir(prefix.c_str(), 0700) != 0 && errno != EEXIST) {
            return;
        }
    }
    (void)mkdir(path.c_str(), 0700);
}

/*
 * 一个虚拟摄像头进程的守卫：起（posix_spawn，输出重定向到日志文件、stdin 接
 * 管道供测试注入触发命令）、等就绪（实例日志出现设备侧发现服务的就绪行）、
 * 停（SIGTERM 优雅退出，超时 SIGKILL 兜底）。实例身份与数据目录由调用方指定，
 * 并排运行的实例必须各用不同的 sn 与 --data-dir（结论）。
 *
 * stdin 管道承载实例的行协议触发（person/burst <N>），
 * 见 device/linux/virtual_camera/src/virtual_camera_main.c 的 StdinTriggerLoop。
 */
class VirtualCameraInstance {
public:
    VirtualCameraInstance(const std::string& binary, const std::string& sn,
        const std::string& prodId, const std::string& dataDir, const std::string& logPath)
        : logPath_(logPath)
    {
        EnsureDirectories(dataDir);
        EnsureDirectories(logPath.substr(0, logPath.find_last_of('/')));
        int logFd = open(logPath.c_str(), O_CREAT | O_WRONLY | O_TRUNC, 0600);
        if (logFd < 0) {
            spawnError_ = "打开日志文件失败: " + logPath;
            return;
        }
        /* stdin 管道：测试向写端注入触发行，实例的读端成为其 stdin。 */
        if (pipe(stdinPipe_) != 0) {
            spawnError_ = "创建 stdin 管道失败";
            (void)close(logFd);
            return;
        }
        /* 进程退出后写端再写会触发 SIGPIPE，忽略之（对 UDP/管道测试进程无副作用）。 */
        (void)signal(SIGPIPE, SIG_IGN);

        /* 参数字符串先在 vector<string> 里存活到 spawn 完成，argv 只存指针。 */
        std::vector<std::string> args;
        args.push_back(binary);
        auto addOption = [&args](const char* name, const std::string& value) {
            args.push_back(name);
            args.push_back(value);
        };
        addOption("--sn", sn);
        addOption("--prod-id", prodId);
        addOption("--data-dir", dataDir);
        addOption("--log-level", "5"); // SDK 的 INFO：就绪行在此级别输出
        std::vector<char*> argv;
        for (const auto& arg : args) {
            argv.push_back(const_cast<char*>(arg.c_str()));
        }
        argv.push_back(nullptr);

        posix_spawn_file_actions_t actions;
        (void)posix_spawn_file_actions_init(&actions);
        (void)posix_spawn_file_actions_adddup2(&actions, logFd, STDOUT_FILENO);
        (void)posix_spawn_file_actions_adddup2(&actions, logFd, STDERR_FILENO);
        (void)posix_spawn_file_actions_addclose(&actions, logFd);
        (void)posix_spawn_file_actions_adddup2(&actions, stdinPipe_[0], STDIN_FILENO);
        (void)posix_spawn_file_actions_addclose(&actions, stdinPipe_[0]);
        int rc = posix_spawn(&pid_, binary.c_str(), &actions, nullptr, argv.data(), environ);
        (void)posix_spawn_file_actions_destroy(&actions);
        (void)close(logFd);
        (void)close(stdinPipe_[0]);
        stdinPipe_[0] = -1;
        if (rc != 0) {
            pid_ = -1;
            spawnError_ = "posix_spawn 失败: " + std::string(strerror(rc));
            (void)close(stdinPipe_[1]);
            stdinPipe_[1] = -1;
        }
    }

    ~VirtualCameraInstance()
    {
        Stop();
    }

    VirtualCameraInstance(const VirtualCameraInstance&) = delete;
    VirtualCameraInstance& operator=(const VirtualCameraInstance&) = delete;

    /* 向实例注入一行触发命令（不带换行符，内部补上）。实例已退出时返回 false。 */
    bool SendLine(const std::string& line)
    {
        if (stdinPipe_[1] < 0) {
            return false;
        }
        int status = 0;
        if (waitpid(pid_, &status, WNOHANG) == pid_) {
            pid_ = -1;
            return false;
        }
        const std::string payload = line + "\n";
        const ssize_t written = write(stdinPipe_[1], payload.c_str(), payload.size());
        return written == static_cast<ssize_t>(payload.size());
    }

    /* 等设备侧发现服务就绪（lan_search_svc.c 的 "start lan search coap server"）。 */
    bool WaitReady(int timeoutSec)
    {
        if (pid_ <= 0) {
            return false;
        }
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeoutSec);
        while (std::chrono::steady_clock::now() < deadline) {
            int status = 0;
            if (waitpid(pid_, &status, WNOHANG) == pid_) {
                pid_ = -1;
                spawnError_ = "虚拟摄像头进程提前退出";
                return false;
            }
            if (ReadFileText(logPath_).find("start lan search coap server") != std::string::npos) {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        spawnError_ = "等待就绪超时";
        return false;
    }

    /* 失败时的日志末尾，供断言消息附带，便于定位。 */
    std::string LogTail(size_t maxBytes = 2000) const
    {
        return TailOf(ReadFileText(logPath_), maxBytes);
    }

    /* 实例是否仍在运行（不回收；「不崩溃」类断言用）。 */
    bool IsAlive() const
    {
        if (pid_ <= 0) {
            return false;
        }
        int status = 0;
        return waitpid(pid_, &status, WNOHANG) != pid_;
    }

    /*
     * 等实例自行退出（解除配对的「重启」模拟：实例在恢复完成后 exit(0)），
     * 不发信号、只等待。返回是否在限定时间内退出；exitCode（可选出参）收
     * 进程退出码（被信号杀死时为 -1）。与 Stop 的分工：Stop 是测试主动关停。
     */
    bool WaitExited(int timeoutSec, int* exitCode = nullptr)
    {
        if (pid_ <= 0) {
            return false;
        }
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeoutSec);
        while (std::chrono::steady_clock::now() < deadline) {
            int status = 0;
            if (waitpid(pid_, &status, WNOHANG) == pid_) {
                pid_ = -1;
                if (exitCode != nullptr) {
                    *exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
                }
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        return false;
    }

    /*
     * 等实例日志出现指定文本（设备侧就绪/状态信号，如 lan search 就绪行、
     * "local sess active"）。100ms 轮询；日志是行缓冲、实时落盘。进程退出
     * 后日志不再更新，本方法会等到超时（需要区分「提前退出」的场景用
     * WaitReady）。
     */
    bool WaitForLog(const std::string& marker, int timeoutSec) const
    {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeoutSec);
        while (std::chrono::steady_clock::now() < deadline) {
            if (LogTail(20000).find(marker) != std::string::npos) {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        return false;
    }

    const std::string& SpawnError() const { return spawnError_; }

    /* 实例的进程号（没有在运行时为 -1）。测试要向它发信号时用，例如先暂停进程、
     * 让它对请求的应答迟到。 */
    pid_t Pid() const { return pid_; }

    /* 测试主动停掉实例（模拟设备重启前的关机）；析构仍会兜底清理。 */
    void Stop()
    {
        if (stdinPipe_[1] >= 0) {
            (void)close(stdinPipe_[1]);
            stdinPipe_[1] = -1;
        }
        if (pid_ <= 0) {
            return;
        }
        (void)kill(pid_, SIGTERM);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (std::chrono::steady_clock::now() < deadline) {
            int status = 0;
            if (waitpid(pid_, &status, WNOHANG) == pid_) {
                pid_ = -1;
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        (void)kill(pid_, SIGKILL);
        int status = 0;
        (void)waitpid(pid_, &status, 0);
        pid_ = -1;
    }

private:
    pid_t pid_ = -1;
    int stdinPipe_[2] = {-1, -1};
    std::string logPath_;
    std::string spawnError_;
};

/*
 * e2e 夹具基类：定位虚拟摄像头二进制并断言其可用（也承担「对端可替换」的
 * 口子：环境变量 ONECONNECT_VC_BIN 指向真实摄像头时，同一套 e2e 直接换对端）。
 */
class VirtualCameraE2eTest : public PublicInterfaceTest {
protected:
    /*
     * 虚拟摄像头二进制位置：环境变量 ONECONNECT_VC_BIN 优先，默认用仓库根
     * build/virtual_camera 下的构建产物（CMake 注入，与 build.sh --e2e 及
     * device/linux/virtual_camera/tools/check_discovery.sh 的目录约定一致）。以后把对端
     * 换成真实摄像头时，同一环境变量也是换对端的口子。
     */
    static std::string VirtualCameraBinaryPath()
    {
        const char* fromEnv = getenv("ONECONNECT_VC_BIN");
        if (fromEnv != nullptr && fromEnv[0] != '\0') {
            return fromEnv;
        }
        return ONECONNECT_VC_BIN_DEFAULT;
    }

    void AssertVirtualCameraAvailable(const std::string& binary)
    {
        struct stat st;
        ASSERT_TRUE(stat(binary.c_str(), &st) == 0 && (st.st_mode & S_IXUSR) != 0)
            << "找不到虚拟摄像头可执行文件: " << binary
            << "\n先在 controller/core/ 下执行 bash build.sh --e2e（会顺带构建虚拟摄像头），"
            << "或用环境变量 ONECONNECT_VC_BIN 指定位置";
    }
};

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS

#endif // ONECONNECT_TESTS_PUBLIC_E2E_CAMERA_FIXTURE_H
