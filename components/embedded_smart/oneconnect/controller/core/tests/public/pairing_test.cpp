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
 * 配对入口的公开接口测试（配对与凭据签发），快速回路部分（无设备、
 * 无网络）。接缝是 DeviceManager::ConfigureNetwork——上游把 PIN 配对与凭据
 * 交付（SPEKE 后经 CloudSetup/v2 下发）合并进这个入口；本仓库在公开层接上
 * 02 定义的凭据来源接缝：请求未带凭据时向 ICredentialIssuer 签发。
 *
 * 断言走公开回调序列与 err:: 独立字面值（见 test_support.h 的约定）。唯一的
 * 内部触点是 IotDeviceAddCache::SetIotDeviceInfoToCache——只用于把设备放进
 * 发现缓存完成布置（等价一次真实扫描），断言不依赖它。真实交付流程
 * （SPEKE→CloudSetup→设备已配对）见 pairing_e2e_test.cpp。
 */

#include "test_support.h"

#include "iotc_device_add_cache.h" /* 仅布置：向发现缓存放入设备 */

#include <condition_variable>
#include <mutex>
#include <string>
#include <vector>

namespace OHOS {
namespace IotcManagement {
namespace tests {

namespace {

/* 上游配网进度状态（BuildRegisterStatus 的取值，经回调 data 的 status 字段送出）。 */
constexpr int32_t kRegisterStatusReady = 101;

/* 设备侧缓冲上限决定的凭据字段长度（comm_def.h）：devId≤40、authCodeId≤32、
 * uidHash≤64；authCode 为 16 字节（规格 9.2.5.3）hex 后 32 位。
 * 期望值用独立字面值核对，不引入设备侧头文件。 */
constexpr size_t kAuthCodeHexLen = 32;
constexpr size_t kAuthCodeIdHexLen = 32;
constexpr size_t kDevIdHexLen = 32;
constexpr size_t kUidHashHexLen = 64;

bool IsHexOf(const std::string& value, size_t expectedLen, bool uppercase)
{
    if (value.size() != expectedLen) {
        return false;
    }
    for (char c : value) {
        const bool isDigit = c >= '0' && c <= '9';
        const bool isLowerHex = !uppercase && c >= 'a' && c <= 'f';
        const bool isUpperHex = uppercase && c >= 'A' && c <= 'F';
        if (!isDigit && !isLowerHex && !isUpperHex) {
            return false;
        }
    }
    return true;
}

bool IsLowerHex(const std::string& value, size_t expectedLen)
{
    return IsHexOf(value, expectedLen, false);
}

struct CallbackRecord {
    int32_t code;
    std::string data;
    std::string msg;
};

/* 收集 ConfigureNetwork 的回调序列。失败路径同步送达，按可异步写以防上游变化。 */
class CallbackSink {
public:
    std::shared_ptr<BaseCallbackImpl> AsCallback()
    {
        auto impl = std::make_shared<BaseCallbackImpl>();
        impl->onResultFunc = [this](int32_t code, const std::string& data, const std::string& msg) {
            std::lock_guard<std::mutex> lock(mutex_);
            records_.push_back({code, data, msg});
            cv_.notify_all();
        };
        return impl;
    }

    size_t Size()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return records_.size();
    }

    CallbackRecord At(size_t index)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return records_.at(index);
    }

    bool WaitFor(size_t count, int timeoutMs)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        return cv_.wait_for(lock, std::chrono::milliseconds(timeoutMs),
            [this, count]() { return records_.size() >= count; });
    }

private:
    std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<CallbackRecord> records_;
};

/* 记录型签发方：记录被咨询的设备，可配置拒签或返回预设凭据。 */
class RecordingIssuer : public ICredentialIssuer {
public:
    bool IssueCredential(const DeviceInfo& device, AuthInfo& credential) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        consultations_ += 1;
        consultedUdid_ = device.udid;
        if (decline_) {
            return false;
        }
        credential = credential_;
        return true;
    }

    void Decline() { decline_ = true; }
    void SetCredential(const AuthInfo& credential) { credential_ = credential; }
    int Consultations()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return consultations_;
    }
    std::string ConsultedUdid()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return consultedUdid_;
    }

private:
    std::mutex mutex_;
    bool decline_ = false;
    int consultations_ = 0;
    std::string consultedUdid_;
    AuthInfo credential_;
};

ConfigureNetworkRequest PairRequest(const std::string& udid, const std::string& pin)
{
    ConfigureNetworkRequest request;
    request.udid = udid;
    request.pinCode = pin;
    request.connectType = ScanProtocol::COAP;
    return request;
}

/* 放进发现缓存的设备：udid 有效、baseUrl 留空——让链路推进到网络边缘后以
 * 上游的 CoAP 连接失败码明确失败（快速回路的可控停点）。 */
DeviceInfo CachedDevice(const std::string& udid)
{
    DeviceInfo info;
    info.udid = udid;
    info.scannedProtocol = ScanProtocol::COAP;
    return info;
}

AuthInfo FullCredential()
{
    AuthInfo credential;
    credential.devId = "e2e-dev-0001";
    credential.authCodeId = "0102030405060708090a0b0c0d0e0f10";
    credential.authCode = "00112233445566778899aabbccddeeff";
    credential.uidHash = "aabbccddeeff00112233445566778899";
    return credential;
}

} // namespace

/* 未初始化：明确失败，不进链路。 */
TEST_F(PublicInterfaceTest, ConfigureNetworkFailsWhenNotInitialized)
{
    CallbackSink sink;
    DeviceManager manager;
    manager.ConfigureNetwork(PairRequest("udid-a", "01234567"), sink.AsCallback());
    ASSERT_EQ(1u, sink.Size());
    EXPECT_EQ(err::kServiceInvalid, sink.At(0).code);
}

/* 请求未带凭据且未装配签发方：参数非法（凭据来源缺失），不进链路。 */
TEST_F(PublicInterfaceTest, ConfigureNetworkRequiresCredentialSourceWhenRequestHasNone)
{
    InitInitialized();
    CallbackSink sink;
    DeviceManager manager;
    manager.ConfigureNetwork(PairRequest("udid-a", "01234567"), sink.AsCallback());
    ASSERT_EQ(1u, sink.Size());
    EXPECT_EQ(err::kInvalidParam, sink.At(0).code);
}

/* 装配了签发方但目标设备不在发现缓存：设备不存在，签发方不被咨询。 */
TEST_F(PublicInterfaceTest, ConfigureNetworkNeedsScannedDeviceForIssuance)
{
    InitInitialized();
    auto issuer = std::make_shared<RecordingIssuer>();
    SetCredentialIssuer(issuer);

    CallbackSink sink;
    DeviceManager manager;
    manager.ConfigureNetwork(PairRequest("udid-unknown", "01234567"), sink.AsCallback());
    ASSERT_EQ(1u, sink.Size());
    EXPECT_EQ(err::kDeviceNotConnected, sink.At(0).code);
    EXPECT_EQ(0, issuer->Consultations());
}

/* 签发方拒签：参数非法，签发方恰好被咨询一次且拿到目标设备。 */
TEST_F(PublicInterfaceTest, ConfigureNetworkFailsWhenIssuerDeclines)
{
    InitInitialized();
    auto issuer = std::make_shared<RecordingIssuer>();
    issuer->Decline();
    SetCredentialIssuer(issuer);
    IotDeviceAddCache::GetInstance().SetIotDeviceInfoToCache("udid-a", CachedDevice("udid-a"));

    CallbackSink sink;
    DeviceManager manager;
    manager.ConfigureNetwork(PairRequest("udid-a", "01234567"), sink.AsCallback());
    ASSERT_EQ(1u, sink.Size());
    EXPECT_EQ(err::kInvalidParam, sink.At(0).code);
    EXPECT_EQ(1, issuer->Consultations());
    EXPECT_EQ("udid-a", issuer->ConsultedUdid());
}

/* 签发出证后链路推进到网络边缘：先到上游的进度回调（status=101 就绪），
 * 随后在设备地址缺失处明确失败（上游 CoAP 连接失败码）。 */
TEST_F(PublicInterfaceTest, ConfigureNetworkIssuesCredentialAndReachesNetworkEdge)
{
    InitInitialized();
    auto issuer = std::make_shared<RecordingIssuer>();
    issuer->SetCredential(FullCredential());
    SetCredentialIssuer(issuer);
    IotDeviceAddCache::GetInstance().SetIotDeviceInfoToCache("udid-a", CachedDevice("udid-a"));

    CallbackSink sink;
    DeviceManager manager;
    manager.ConfigureNetwork(PairRequest("udid-a", "01234567"), sink.AsCallback());

    ASSERT_TRUE(sink.WaitFor(2, 5000)) << "等待进度+失败两次回调超时";
    EXPECT_EQ(err::kFinish, sink.At(0).code);
    EXPECT_NE(std::string::npos,
        sink.At(0).data.find("\"status\":" + std::to_string(kRegisterStatusReady)));
    EXPECT_EQ(err::kCoapNetConnFailed, sink.At(1).code);
    EXPECT_NE(std::string::npos, sink.At(1).msg.find("baseUrl is empty"));
    EXPECT_EQ(1, issuer->Consultations());
    EXPECT_EQ("udid-a", issuer->ConsultedUdid());
}

/* 调用方自带完整凭据（云平台路径 / 固定凭据）：不咨询签发方，链路照走。 */
TEST_F(PublicInterfaceTest, ConfigureNetworkSkipsIssuerWhenRequestCarriesCredential)
{
    InitInitialized();
    auto issuer = std::make_shared<RecordingIssuer>();
    SetCredentialIssuer(issuer);
    IotDeviceAddCache::GetInstance().SetIotDeviceInfoToCache("udid-a", CachedDevice("udid-a"));

    ConfigureNetworkRequest request = PairRequest("udid-a", "01234567");
    request.authInfo = FullCredential();

    CallbackSink sink;
    DeviceManager manager;
    manager.ConfigureNetwork(request, sink.AsCallback());
    ASSERT_TRUE(sink.WaitFor(2, 5000)) << "等待进度+失败两次回调超时";
    EXPECT_EQ(err::kCoapNetConnFailed, sink.At(1).code);
    EXPECT_EQ(0, issuer->Consultations());
}

/* 上游按 connectType 分流：配对入口只支持 COAP（Wi-Fi 配网另走 Wi-Fi 入口，
 * 且要求 ssid），默认 WIFI + 空 ssid 在上游校验处被拒。 */
TEST_F(PublicInterfaceTest, ConfigureNetworkRejectsNonCoapConnectType)
{
    InitInitialized();
    ConfigureNetworkRequest request;
    request.udid = "udid-a";
    request.pinCode = "01234567";
    request.authInfo = FullCredential();
    /* connectType 留默认 WIFI，wifiSsid 为空。 */

    CallbackSink sink;
    DeviceManager manager;
    manager.ConfigureNetwork(request, sink.AsCallback());
    ASSERT_EQ(1u, sink.Size());
    EXPECT_EQ(err::kInvalidParam, sink.At(0).code);
}

/*
 * 默认签发方（控制中枢自签发）：凭据字段格式受设备侧缓冲上限约束
 * （见上方长度常量的注释）；uidHash 绑定控制端身份（同一台控制中枢跨重启稳定、
 * 异机互异——异机情形由 pairing_e2e 的「另一台控制端被拒」覆盖）。
 */
TEST_F(PublicInterfaceTest, LocalCredentialIssuerIssuesWellFormedCredential)
{
    auto issuer = std::make_shared<LocalCredentialIssuer>();
    DeviceInfo device;
    device.udid = "udid-a";
    AuthInfo credential;
    ASSERT_TRUE(issuer->IssueCredential(device, credential));
    EXPECT_TRUE(IsLowerHex(credential.authCode, kAuthCodeHexLen));
    EXPECT_TRUE(IsLowerHex(credential.authCodeId, kAuthCodeIdHexLen));
    EXPECT_TRUE(IsLowerHex(credential.devId, kDevIdHexLen));
    /* uidHash 走核心的 sha256 十六进制规范（CryptoSha256::ToHexString，大写），
     * 与 udid 等既有标识同约定；设备侧只做字符串比对，大小写不影响语义。 */
    EXPECT_TRUE(IsHexOf(credential.uidHash, kUidHashHexLen, true));
}

TEST_F(PublicInterfaceTest, LocalCredentialIssuerBindsToControllerIdentity)
{
    auto first = std::make_shared<LocalCredentialIssuer>();
    auto second = std::make_shared<LocalCredentialIssuer>();
    DeviceInfo device;
    AuthInfo credFromFirst;
    AuthInfo credFromSecond;
    ASSERT_TRUE(first->IssueCredential(device, credFromFirst));
    ASSERT_TRUE(second->IssueCredential(device, credFromSecond));
    /* uidHash 源自控制端身份：同机稳定。 */
    EXPECT_EQ(credFromFirst.uidHash, credFromSecond.uidHash);
    /* 其余字段每次签发随机。 */
    EXPECT_NE(credFromFirst.authCode, credFromSecond.authCode);
    EXPECT_NE(credFromFirst.authCodeId, credFromSecond.authCodeId);
    EXPECT_NE(credFromFirst.devId, credFromSecond.devId);
}

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS
