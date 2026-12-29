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
 * 公共接口测试的共享工具（测试只经公共接口进入，见规格的测试决定）：
 * 每个用例独立的键值根目录、日志捕获、结果记录回调。
 */

#ifndef ONECONNECT_TESTS_PUBLIC_SUPPORT_H
#define ONECONNECT_TESTS_PUBLIC_SUPPORT_H

#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include "iotc_device_manager.h"
#include "iotc_management.h"
#include "oneconnect_config.h"
#include "oneconnect_credential.h"
#include "oneconnect_log.h"

namespace OHOS {
namespace IotcManagement {
namespace tests {

/*
 * 错误码常量：取值来自 docs/api.md 记录的对外契约（与上游
 * services/client、connect_adapter 的行为一致），测试用独立字面值核对，
 * 不引入协议核心的内部头文件。
 */
namespace err {

/* err::kSuccess：调用成功。 */
constexpr int32_t kSuccess = 0;
/* err::kNotSupported：请求的能力未编译进来。 */
constexpr int32_t kNotSupported = 1006;
/* err::kInvalidParam：入参非法。 */
constexpr int32_t kInvalidParam = 1003;
/* err::kDeviceNotConnected：目标设备不存在或未连接。 */
constexpr int32_t kDeviceNotConnected = 1030;
/* err::kKvInitFailed：键值存储初始化失败。 */
constexpr int32_t kKvInitFailed = 1024;
/* err::kServiceInvalid：协议核心未初始化（上游客户端同值）。 */
constexpr int32_t kServiceInvalid = 1000050;
/* err::kFinish：进度/中间结果（上游 COMMON_FINISH，配网进度经 data 的 status
 * 字段送出 101/102/103），不是最终结果。 */
constexpr int32_t kFinish = 2;
/* err::kCoapNetConnFailed：CoAP 连接失败（设备地址缺失等，上游同值）。 */
constexpr int32_t kCoapNetConnFailed = 1035;
/* err::kAuthInvalid：凭据核对不过（连接请求的凭据与设备已配对的不符）。 */
constexpr int32_t kAuthInvalid = 1031;

} // namespace err

/* 每个用例一个独立的临时目录。 */
class TempDir {
public:
    TempDir()
    {
        std::string tmpl = "/tmp/oneconnect_test_XXXXXX";
        std::vector<char> buffer(tmpl.begin(), tmpl.end());
        buffer.push_back('\0');
        char* dir = mkdtemp(buffer.data());
        path_ = (dir != nullptr) ? std::string(dir) : std::string();
    }

    ~TempDir()
    {
        if (!path_.empty()) {
            /* 直接用 std::filesystem 递归删除（原来经 system("rm -rf ...") 起
             * shell）；失败静默——临时目录尽力而为。 */
            std::error_code ec;
            std::filesystem::remove_all(path_, ec);
        }
    }

    const std::string& Path() const { return path_; }

private:
    std::string path_;
};

/* 记录扫描结果的回调。 */
class RecordingScanCallback : public DeviceScanCallback {
public:
    void OnDeviceDiscovered(const std::vector<DeviceInfo>& scanResult) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        discovered_.insert(discovered_.end(), scanResult.begin(), scanResult.end());
    }

    void OnDeviceDiscoveryFinished() override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        finished_ = true;
    }

    void OnFailure(int32_t errorCode, const std::string& msg) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        failed_ = true;
        errorCode_ = errorCode;
        errorMsg_ = msg;
    }

    bool Discovered() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return !discovered_.empty();
    }

    bool Finished() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return finished_;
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

    std::string ErrorMsg() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return errorMsg_;
    }

private:
    mutable std::mutex mutex_;
    std::vector<DeviceInfo> discovered_;
    bool finished_ = false;
    bool failed_ = false;
    int32_t errorCode_ = 0;
    std::string errorMsg_;
};

/* 记录配对结果的回调。 */
class RecordingConnectCallback : public DeviceConnectCallback {
public:
    void OnDeviceConnect(std::shared_ptr<ConnectSession> session) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        connected_ = true;
        session_ = session;
    }

    void OnFailure(int32_t errorCode, const std::string& msg) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        failed_ = true;
        errorCode_ = errorCode;
        errorMsg_ = msg;
    }

    bool Connected() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return connected_;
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

    std::string ErrorMsg() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return errorMsg_;
    }

    std::shared_ptr<ConnectSession> Session() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return session_;
    }

private:
    mutable std::mutex mutex_;
    bool connected_ = false;
    bool failed_ = false;
    int32_t errorCode_ = 0;
    std::string errorMsg_;
    std::shared_ptr<ConnectSession> session_;
};

/* 捕获协议日志的输出端。 */
class LogCapture {
public:
    LogCapture()
    {
        output_ = [this](LogLevel level, const std::string& message) {
            std::lock_guard<std::mutex> lock(mutex_);
            entries_.emplace_back(level, message);
        };
    }

    void Start()
    {
        entries_.clear();
        SetProtocolLogOutput(output_);
    }

    void Stop() { SetProtocolLogOutput(ProtocolLogOutput()); }

    size_t Count() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return entries_.size();
    }

    size_t CountAt(LogLevel level) const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        size_t count = 0;
        for (const auto& entry : entries_) {
            if (entry.first == level) {
                ++count;
            }
        }
        return count;
    }

    bool Contains(const std::string& fragment) const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& entry : entries_) {
            if (entry.second.find(fragment) != std::string::npos) {
                return true;
            }
        }
        return false;
    }

private:
    mutable std::mutex mutex_;
    std::vector<std::pair<LogLevel, std::string>> entries_;
    ProtocolLogOutput output_;
};

/*
 * 公共接口测试的公共夹具：用例开始前配置独立的键值根目录与安静的日志，
 * 结束后释放协议核心并复位全局状态，保证用例互不干扰。
 */
class PublicInterfaceTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        tempDir_ = std::make_unique<TempDir>();
        ASSERT_FALSE(tempDir_->Path().empty()) << "无法创建临时目录";
        SetKvRootDir(tempDir_->Path());
        SetProtocolLogEnabled(true);
        SetProtocolLogLevel(LogLevel::INFO);
        SetProtocolLogOutput(ProtocolLogOutput()); // 默认 stderr，需要捕获的用例自行安装
    }

    void TearDown() override
    {
        DeviceManager manager;
        (void)manager.ReleaseDevice();
        SetCredentialIssuer(nullptr);
        SetProtocolLogEnabled(true);
        SetProtocolLogLevel(LogLevel::INFO);
        SetProtocolLogOutput(ProtocolLogOutput());
        SetKvRootDir("");
    }

    /* 大多数用例要先初始化；键值根目录已由夹具配好。 */
    void InitInitialized()
    {
        DeviceManager manager;
        ASSERT_EQ(err::kSuccess, manager.InitDevice());
    }

    std::unique_ptr<TempDir> tempDir_;
};

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS

#endif // ONECONNECT_TESTS_PUBLIC_SUPPORT_H
