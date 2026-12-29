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
 * 控制端 CLI（e2e 测试载体）：一个独立进程扮演一个控制端。
 *
 * 为什么需要它：协议核心的单例状态（扫描缓存、会话表、PUUID、单飞连接锁）
 * 都以进程为单位，进程内的测试进程本身就是控制端 A；「另一台未配对控制端」
 * 与「控制中枢重启后凭既有凭据重建会话」都只能用独立进程扮演。--kv-root 决定
 * 控制端身份（PUUID 及其派生的 uidHash 都来自它），不同目录即不同控制端。
 * 它也是 06 上板前手动联调的雏形（scan/pair/connect 三个动作）。
 *
 * 用法：
 *   controller_cli --kv-root <dir> --action scan
 *   controller_cli --kv-root <dir> --action pair [--sn <sn>] [--pin <pin>] [--cred-out <file>]
 *   controller_cli --kv-root <dir> --action connect --udid <udid> --cred-in <file>
 *   controller_cli --kv-root <dir> --action unpair --udid <udid> --cred-in <file>
 *   controller_cli --kv-root <dir> --action watch --udid <udid> --cred-in <file> [--timeout <sec>]
 *   （pair 的 --sn 按序列号选目标：网线上存在其他 OneConnect 设备——并行的
 *   联调实例或真实摄像头——时必须给，否则按首条应答选，谁先到选谁。）
 *
 * 输出（stdout，行首 VC-CLI 供测试断言）：
 *   VC-CLI scan udid=<..> sn=<脱敏sn> devId=<..> prodId=<..> baseUrl=<..>  每台设备一行
 *   （devId 为空即未配对/未配网；解除配对后的「回到未配对」以此断言。）
 *   VC-CLI scan finished devices=<n>
 *   VC-CLI pair ok / VC-CLI pair fail code=<n> msg=<..>
 *   VC-CLI connect ok udid=<..> / VC-CLI connect fail code=<n> msg=<..>
 *   VC-CLI unpair ok udid=<..> / VC-CLI unpair fail ...（发送/删记录的失败明细）
 *   VC-CLI event udid=<..> name=<..> data=<..>（watch 期间收到的每条上报各一行）
 *   VC-CLI watch finished events=<n>（watch 等满 --timeout 秒后收尾）
 *   VC-CLI cred-out <path>（pair 时把签发出的凭据写盘，无论配对成败——
 *   被拒的凭据正是「另一台控制端」测试要拿去碰壁的东西）
 *
 * 退出码：0 成功；1 用法错误；2 初始化失败；3 未发现目标设备；4 动作失败。
 * 凭据文件为四行 key=value（devId/authCodeId/authCode/uidHash），纯测试格式，
 * 模拟控制中枢应用侧的凭据保管（协议核心不承担凭据保管）。
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "iotc_device_manager.h"
#include "oneconnect_config.h"
#include "oneconnect_credential.h"

namespace {

using OHOS::IotcManagement::AuthInfo;
using OHOS::IotcManagement::BaseCallbackImpl;
using OHOS::IotcManagement::ConnectRequest;
using OHOS::IotcManagement::ConnectSession;
using OHOS::IotcManagement::ConfigureNetworkRequest;
using OHOS::IotcManagement::DeviceInfo;
using OHOS::IotcManagement::DeviceManager;
using OHOS::IotcManagement::DeviceScanCallback;
using OHOS::IotcManagement::ScanProtocol;
using OHOS::IotcManagement::ScanRequest;
using OHOS::IotcManagement::SetKvRootDir;

/* 回调结果码的独立字面值（与 docs/api.md 的对外契约一致，同 e2e 测试约定）：
 * 0=成功，2=进度/中间结果（配网进度 101/102/103 经 data 送出），1030=目标
 * 设备不存在或未连接。 */
constexpr int32_t kResultSuccess = 0;
constexpr int32_t kResultFinish = 2;
constexpr int32_t kErrDeviceNotConnected = 1030;

constexpr const char* kUsage =
    "用法: controller_cli --kv-root <dir> --action scan|pair|connect|unpair|watch\n"
    "      pair 可选 --sn <sn> --pin <pin> --cred-out <file> --timeout <sec>\n"
    "      connect/unpair/watch 必选 --udid <udid> --cred-in <file>，可选 --timeout <sec>\n"
    "      （pair 的 --sn 按 sn 选配对目标：网线上存在其他 OneConnect 设备时必须给）";

/* 记录型包装：默认签发方出证后留一份（凭据文件用）。 */
class RecordingLocalIssuer : public OHOS::IotcManagement::LocalCredentialIssuer {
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

/* 等待式的扫描回调（与 e2e 夹具同款语义，CLI 自带一份，避免测试头依赖）。 */
class CliScanCallback : public DeviceScanCallback {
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
        errorMsg_ = msg;
        cv_.notify_all();
    }

    bool WaitFinished(int timeoutSec)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait_for(lock, std::chrono::seconds(timeoutSec),
            [this] { return finished_ || failed_; });
        return finished_;
    }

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

    const std::string& ErrorMsg() const { return errorMsg_; }

private:
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<DeviceInfo> devices_;
    bool finished_ = false;
    bool failed_ = false;
    std::string errorMsg_;
};

/* CLI 自带的连接回调（公开头里只有抽象类）。 */
class CliConnectCallback : public OHOS::IotcManagement::DeviceConnectCallback {
public:
    std::function<void(std::shared_ptr<ConnectSession>)> onConnected;
    std::function<void(int32_t, const std::string&)> onFailed;

    void OnDeviceConnect(std::shared_ptr<ConnectSession> session) override
    {
        if (onConnected) {
            onConnected(session);
        }
    }

    void OnFailure(int32_t errorCode, const std::string& msg) override
    {
        if (onFailed) {
            onFailed(errorCode, msg);
        }
    }
};

/* 等待配对/连接的最终结果（跳过进度回调）。 */
class ResultWaiter {
public:
    void OnFinal(int32_t code, const std::string& msg)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        done_ = true;
        code_ = code;
        msg_ = msg;
        cv_.notify_all();
    }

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

private:
    std::mutex mutex_;
    std::condition_variable cv_;
    bool done_ = false;
    int32_t code_ = 0;
    std::string msg_;
};

/* 发现应答里 sn 按官方脱敏规则折叠（dfx_anonymize.c 的 SN_ANONYMIZE_RULE，
 * 区间替换为单个 '*'）：len ∈ [1,5] → "*"；len ∈ [6,12] → 前2+'*'+后2；
 * len ≥ 13 → 前3+'*'+后3。--sn 传完整序列号，这里折叠成应答里的形态。
 * 规则的第二份副本在 e2e_camera_fixture.h（MaskedSnForDiscovery：CLI 不链
 * gtest、不能引测试头），两处都注明对方与上游出处，改规则须双边同步。 */
static std::string MaskTargetSn(const std::string& sn)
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

void WriteCredentialFile(const std::string& path, const AuthInfo& credential)
{
    std::ofstream file(path);
    file << "devId=" << credential.devId << "\n";
    file << "authCodeId=" << credential.authCodeId << "\n";
    file << "authCode=" << credential.authCode << "\n";
    file << "uidHash=" << credential.uidHash << "\n";
}

bool ReadCredentialFile(const std::string& path, AuthInfo& credential)
{
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);
        if (key == "devId") {
            credential.devId = value;
        } else if (key == "authCodeId") {
            credential.authCodeId = value;
        } else if (key == "authCode") {
            credential.authCode = value;
        } else if (key == "uidHash") {
            credential.uidHash = value;
        }
    }
    return !credential.devId.empty() && !credential.authCodeId.empty() && !credential.authCode.empty();
}

} // namespace

/* 订阅期间收到的上报逐条打印（watch 动作）。 */
class EventRecorder : public OHOS::IotcManagement::EventObserver {
public:
    void OnEvent(const std::string& udid, const std::string& eventName, const std::string& data) override
    {
        std::cout << "VC-CLI event udid=" << udid << " name=" << eventName << " data=" << data
            << std::endl;
        ++count_;
    }

    /* 等满 durationSec，返回期间收到的上报条数。 */
    int CountAfter(int durationSec)
    {
        std::this_thread::sleep_for(std::chrono::seconds(durationSec));
        return count_;
    }

private:
    std::atomic<int> count_ { 0 };
};

/* 凭既有凭据建会话（connect / unpair / watch 三个动作共用的前半段）：目标须在本轮
 * 扫描结果里，凭据从文件读入。成功时 session 非空并返回 true；失败时 code 与 msg
 * 带回原因（未扫到目标 1030、等不到结果 -1，其余为协议核心的错误码）。 */
bool ConnectWithCredential(DeviceManager& manager, const std::vector<DeviceInfo>& devices, const std::string& udid,
    const std::string& credIn, int timeoutSec, std::shared_ptr<ConnectSession>& session, int32_t& code,
    std::string& msg)
{
    const auto found = std::find_if(devices.begin(), devices.end(),
        [&udid](const DeviceInfo& device) { return device.udid == udid; });
    if (found == devices.end()) {
        code = kErrDeviceNotConnected;
        msg = "target udid not found in scan";
        return false;
    }

    AuthInfo credential;
    if (!ReadCredentialFile(credIn, credential)) {
        std::cerr << "凭据文件不完整: " << credIn << std::endl;
        std::exit(1);
    }
    ConnectRequest request;
    request.udid = udid;
    request.connectType = ScanProtocol::COAP;
    request.authInfo = credential;

    auto waiter = std::make_shared<ResultWaiter>();
    auto callback = std::make_shared<CliConnectCallback>();
    callback->onConnected = [&session, waiter](std::shared_ptr<ConnectSession> connected) {
        session = connected;
        waiter->OnFinal(kResultSuccess, "connected");
    };
    callback->onFailed = [waiter](int32_t errorCode, const std::string& failedMsg) {
        waiter->OnFinal(errorCode, failedMsg);
    };
    manager.ConnectDevice(request, callback);

    if (!waiter->Wait(timeoutSec, &code, &msg)) {
        code = -1;
        msg = "timeout";
        return false;
    }
    return code == kResultSuccess;
}

int main(int argc, char* argv[])
{
    std::string kvRoot;
    std::string action;
    std::string pin = "01234567"; // 虚拟摄像头的固定开发 PIN（约定）
    std::string credOut;
    std::string credIn;
    std::string udid;
    std::string targetSn;
    int timeoutSec = 60;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) {
                std::cerr << "缺少参数值: " << arg << "\n" << kUsage << std::endl;
                std::exit(1);
            }
            return argv[++i];
        };
        if (arg == "--kv-root") {
            kvRoot = next();
        } else if (arg == "--action") {
            action = next();
        } else if (arg == "--pin") {
            pin = next();
        } else if (arg == "--cred-out") {
            credOut = next();
        } else if (arg == "--cred-in") {
            credIn = next();
        } else if (arg == "--udid") {
            udid = next();
        } else if (arg == "--sn") {
            targetSn = next();
        } else if (arg == "--timeout") {
            timeoutSec = std::atoi(next().c_str());
        } else {
            std::cerr << "未知参数: " << arg << "\n" << kUsage << std::endl;
            return 1;
        }
    }
    if (kvRoot.empty() || action.empty() ||
        ((action == "connect" || action == "unpair" || action == "watch") &&
            (udid.empty() || credIn.empty()))) {
        std::cerr << kUsage << std::endl;
        return 1;
    }

    SetKvRootDir(kvRoot);
    DeviceManager manager;
    if (manager.InitDevice() != kResultSuccess) {
        std::cout << "VC-CLI init fail" << std::endl;
        return 2;
    }

    /* 每个动作都先扫描：配对与连接都要求目标设备在发现缓存里（上游
     * GetDeviceInfo 从扫描缓存取设备）。 */
    auto scanCallback = std::make_shared<CliScanCallback>();
    manager.StartScanDevice(ScanRequest(), scanCallback);
    if (!scanCallback->WaitFinished(60)) {
        std::cout << "VC-CLI scan timeout" << std::endl;
        return 3;
    }
    manager.StopScanDevice();
    const auto devices = scanCallback->UniqueDevices();
    if (action == "scan") {
        for (const auto& device : devices) {
            std::cout << "VC-CLI scan udid=" << device.udid << " sn=" << device.deviceSn
                      << " devId=" << device.deviceId
                      << " prodId=" << device.prodId
                      << " baseUrl=" << device.baseUrl << std::endl;
        }
        std::cout << "VC-CLI scan finished devices=" << devices.size() << std::endl;
        return 0;
    }
    if (devices.empty()) {
        std::cout << "VC-CLI scan finished devices=0" << std::endl;
        return 3;
    }

    /* 配对目标的选择：--sn 给定则按序列号选（网线上可能有非本 CLI 的
     * OneConnect 设备——并行的联调实例或真实摄像头，首条是谁取决于应答
     * 时序）；未给定时保持首条（网线干净时的既有行为）。发现应答里只有
     * **脱敏后**的 sn（官方折叠规则，前3+'*'+后3），匹配按折叠形态进行。 */
    const DeviceInfo* target = &devices.front();
    if (!targetSn.empty()) {
        const std::string masked = MaskTargetSn(targetSn);
        target = nullptr;
        for (const auto& device : devices) {
            if (device.deviceSn == masked) {
                target = &device;
                break;
            }
        }
        if (target == nullptr) {
            std::cout << "VC-CLI pair fail code=3 msg=sn not found: " << targetSn
                      << " (masked " << masked << ")" << std::endl;
            return 3;
        }
    }

    if (action == "pair") {
        auto issuer = std::make_shared<RecordingLocalIssuer>();
        SetCredentialIssuer(issuer);

        ConfigureNetworkRequest request;
        request.udid = target->udid;
        request.pinCode = pin;
        request.connectType = ScanProtocol::COAP;

        auto waiter = std::make_shared<ResultWaiter>();
        auto callback = std::make_shared<BaseCallbackImpl>();
        callback->onResultFunc = [waiter](int32_t code, const std::string& data,
            const std::string& msg) {
            if (code == kResultFinish) {
                return; /* 进度回调（配网进度 101/102/103），等最终结果 */
            }
            waiter->OnFinal(code, msg);
        };
        manager.ConfigureNetwork(request, callback);

        int32_t code = -1;
        std::string msg;
        if (!waiter->Wait(timeoutSec, &code, &msg)) {
            std::cout << "VC-CLI pair fail code=-1 msg=timeout" << std::endl;
            return 4;
        }
        /* 无论成败都把签发出的凭据落盘：被拒的凭据正是测试要拿去碰壁的东西。 */
        if (!credOut.empty() && issuer->Issued().devId != "") {
            WriteCredentialFile(credOut, issuer->Issued());
            std::cout << "VC-CLI cred-out " << credOut << std::endl;
        }
        if (code == kResultSuccess) {
            std::cout << "VC-CLI pair ok" << std::endl;
            return 0;
        }
        std::cout << "VC-CLI pair fail code=" << code << " msg=" << msg << std::endl;
        return 4;
    }

    if (action == "connect") {
        std::shared_ptr<ConnectSession> session;
        int32_t code = -1;
        std::string msg;
        if (!ConnectWithCredential(manager, devices, udid, credIn, timeoutSec, session, code, msg)) {
            std::cout << "VC-CLI connect fail code=" << code << " msg=" << msg << std::endl;
            return code == kErrDeviceNotConnected ? 3 : 4;
        }
        std::cout << "VC-CLI connect ok udid=" << udid << std::endl;
        return 0;
    }

    if (action == "unpair") {
        /* 解除配对（契约，docs/contracts/unpair-command.md）：先凭
         * 既有凭据建会话，发「解除配对」命令（提交层结果 + 命令回执说明见
         * 契约文档 §2/§4），再删本侧设备记录。09 真机冒烟与手动联调用。 */
        std::shared_ptr<ConnectSession> session;
        int32_t code = -1;
        std::string msg;
        if (!ConnectWithCredential(manager, devices, udid, credIn, timeoutSec, session, code, msg)) {
            std::cout << "VC-CLI unpair fail code=" << code << " msg=" << msg << std::endl;
            return code == kErrDeviceNotConnected ? 3 : 4;
        }

        /* 命令的提交结果（返回值只表示提交）；设备侧回执经订阅事件观察
         * （契约 §2），CLI 不订阅，受理与否以设备侧行为（恢复/重启）为准。 */
        const int32_t sendRet = session->SendCommand("customSecData",
            R"([{"sid":"cust.unpair","data":{"unpair":1}}])");
        const int32_t releaseRet = session->Release();
        if (sendRet == kResultSuccess && releaseRet == kResultSuccess) {
            std::cout << "VC-CLI unpair ok udid=" << udid << std::endl;
            return 0;
        }
        std::cout << "VC-CLI unpair fail send=" << sendRet << " release=" << releaseRet << std::endl;
        return 4;
    }

    if (action == "watch") {
        /* 订阅设备上报并等满 --timeout 秒（联调与 09 真机冒烟用）：订阅后先发一条
         * 指令，设备才会把本会话记为活跃（api.md 能力三）。发的是空的字符状态数组：
         * 设备侧把它当作「上报全部服务的状态」，不改设备状态，也不依赖设备有哪些服务。 */
        std::shared_ptr<ConnectSession> session;
        int32_t code = -1;
        std::string msg;
        if (!ConnectWithCredential(manager, devices, udid, credIn, timeoutSec, session, code, msg)) {
            std::cout << "VC-CLI watch fail code=" << code << " msg=" << msg << std::endl;
            return code == kErrDeviceNotConnected ? 3 : 4;
        }
        auto recorder = std::make_shared<EventRecorder>();
        const int32_t subscribeRet = session->SubscribeEvent(recorder);
        int32_t sendRet = -1;
        if (subscribeRet == kResultSuccess) {
            sendRet = session->SendCommand("customSecData", "[]");
        }
        const int count = recorder->CountAfter(timeoutSec);
        session->UnsubscribeEvent();
        session->Release();
        if (subscribeRet != kResultSuccess || sendRet != kResultSuccess) {
            std::cout << "VC-CLI watch fail subscribe=" << subscribeRet << " send=" << sendRet << std::endl;
            return 4;
        }
        std::cout << "VC-CLI watch finished events=" << count << std::endl;
        return 0;
    }

    std::cerr << kUsage << std::endl;
    return 1;
}
