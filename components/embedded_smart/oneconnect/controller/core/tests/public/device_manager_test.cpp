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
 * 生命周期与「请求无法满足」时的行为的公共接口测试：没有已发现的设备、还没初始化、
 * 请求不带协议核心编入的扫描位等情况下，必须以明确的失败结果回应，绝不假装成功。
 */

#include "test_support.h"

namespace OHOS {
namespace IotcManagement {
namespace tests {

namespace {

ConnectRequest MakeConnectRequest(const std::string& udid)
{
    ConnectRequest request;
    request.udid = udid;
    request.pinCode = "12345678";
    request.connectType = ScanProtocol::COAP;
    return request;
}

class CountingEventObserver : public EventObserver {
public:
    void OnEvent(const std::string& udid, const std::string& eventName,
        const std::string& data) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++eventCount_;
        lastUdid_ = udid;
        lastEventName_ = eventName;
        lastData_ = data;
    }

    int EventCount() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return eventCount_;
    }

private:
    mutable std::mutex mutex_;
    int eventCount_ = 0;
public:
    std::string lastUdid_;
    std::string lastEventName_;
    std::string lastData_;
};

} // namespace

// ---------------------------------------------------------------------------
// 生命周期
// ---------------------------------------------------------------------------

TEST_F(PublicInterfaceTest, LifecycleInitToggleLogRelease)
{
    DeviceManager manager;

    ASSERT_EQ(err::kSuccess, manager.InitDevice());

    // 日志开关来回切，不破坏生命周期（输出默认走 stderr，不在此断言内容）。
    SetProtocolLogEnabled(false);
    ASSERT_FALSE(IsProtocolLogEnabled());
    SetProtocolLogEnabled(true);
    ASSERT_TRUE(IsProtocolLogEnabled());
    SetProtocolLogLevel(LogLevel::DEBUG);
    ASSERT_EQ(LogLevel::DEBUG, GetProtocolLogLevel());

    ASSERT_EQ(err::kSuccess, manager.ReleaseDevice());
}

TEST_F(PublicInterfaceTest, InitIsIdempotentAndReleaseRepeatable)
{
    DeviceManager manager;
    ASSERT_EQ(err::kSuccess, manager.InitDevice());
    ASSERT_EQ(err::kSuccess, manager.InitDevice());
    ASSERT_EQ(err::kSuccess, manager.ReleaseDevice());
    ASSERT_EQ(err::kSuccess, manager.ReleaseDevice());
}

TEST_F(PublicInterfaceTest, OperationsBeforeInitReportServiceInvalid)
{
    DeviceManager manager;

    auto scanCallback = std::make_shared<RecordingScanCallback>();
    manager.StartScanDevice(ScanRequest(), scanCallback);
    EXPECT_TRUE(scanCallback->Failed());
    EXPECT_EQ(err::kServiceInvalid, scanCallback->ErrorCode());
    EXPECT_FALSE(scanCallback->Discovered());

    auto connectCallback = std::make_shared<RecordingConnectCallback>();
    manager.ConnectDevice(MakeConnectRequest("any-udid"), connectCallback);
    EXPECT_TRUE(connectCallback->Failed());
    EXPECT_EQ(err::kServiceInvalid, connectCallback->ErrorCode());
}

// ---------------------------------------------------------------------------
// 发现设备：只编入了 CoAP 扫描链路（IOTC_COAP_SUPPORT），不带 CoAP 扫描位的
// 请求必须同步报「不支持」，不得假装成功。带 CoAP 位的真实扫描行为在
// discovery_e2e_test.cpp覆盖。
// ---------------------------------------------------------------------------

TEST_F(PublicInterfaceTest, ScanWithoutCoapAttributeIsRejectedAsUnsupported)
{
    InitInitialized();
    DeviceManager manager;

    ScanRequest request;
    request.scanType = ScanProtocol::WIFI; // 只有 CoAP 链路被编入，WIFI 位匹配不到任何链路
    auto scanCallback = std::make_shared<RecordingScanCallback>();
    manager.StartScanDevice(request, scanCallback);

    // 上游 device_add_impl 在没有任何扫描链路匹配请求类型时同步报
    // COMMON_NOT_SUPPORT + "requested scan type not supported"。
    ASSERT_TRUE(scanCallback->Failed());
    EXPECT_EQ(err::kNotSupported, scanCallback->ErrorCode());
    EXPECT_NE(std::string::npos, scanCallback->ErrorMsg().find("not supported"));
    EXPECT_FALSE(scanCallback->Discovered());
    EXPECT_FALSE(scanCallback->Finished());

    // 停止扫描是安静的无害操作。
    manager.StopScanDevice();
}

// ---------------------------------------------------------------------------
// 配对：没有已发现的设备时，配对必须明确失败
// ---------------------------------------------------------------------------

TEST_F(PublicInterfaceTest, ConnectReportsDeviceNotFoundUntilDiscoveryIsPorted)
{
    InitInitialized();
    DeviceManager manager;

    auto connectCallback = std::make_shared<RecordingConnectCallback>();
    manager.ConnectDevice(MakeConnectRequest("udid-not-in-cache"), connectCallback);

    // connect_adapter 对未知设备同步报 IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED。
    ASSERT_TRUE(connectCallback->Failed());
    EXPECT_EQ(err::kDeviceNotConnected, connectCallback->ErrorCode());
    EXPECT_FALSE(connectCallback->Connected());
}

// ---------------------------------------------------------------------------
// 订阅设备上报：会话级接口对未知设备必须明确失败
// ---------------------------------------------------------------------------

TEST_F(PublicInterfaceTest, SessionSubscribeReportsDeviceNotFoundUntilEventsArePorted)
{
    InitInitialized();

    ConnectSession session("udid-not-in-cache", ScanProtocol::COAP);
    EXPECT_EQ("udid-not-in-cache", session.GetUdid());
    EXPECT_EQ(ScanProtocol::COAP, session.GetScannedProtocol());

    auto observer = std::make_shared<CountingEventObserver>();
    int32_t ret = session.SubscribeEvent(observer);
    EXPECT_EQ(err::kDeviceNotConnected, ret);
    EXPECT_EQ(0, observer->EventCount());

    ret = session.SendCommand("customSecData", "{}");
    EXPECT_EQ(err::kDeviceNotConnected, ret);

    ret = session.Release();
    EXPECT_EQ(err::kDeviceNotConnected, ret);
}

TEST_F(PublicInterfaceTest, SessionRejectsNullObservers)
{
    InitInitialized();
    ConnectSession session("some-udid", ScanProtocol::COAP);

    EXPECT_EQ(err::kInvalidParam, session.SubscribeEvent(nullptr));
    EXPECT_EQ(err::kInvalidParam, session.SubscribeConnectState(nullptr));
}

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS
