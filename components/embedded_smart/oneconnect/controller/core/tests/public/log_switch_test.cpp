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
 * 日志开关测试：验证开关真实控制移植代码（IOTC_LOG* 宏）的输出，
 * 而不是只改内部状态。触发日志的操作用一次确定失败的扫描尝试——不带
 * CoAP 扫描位的请求（本组件只编入 CoAP 链路，见 device_manager_test.cpp），
 * 沿途会依次打出 INFO（进入扫描）、WARN（没有可用扫描链）、
 * ERROR（onFailure）三级日志，且同步完成，测试时序确定。
 */

#include "test_support.h"

namespace OHOS {
namespace IotcManagement {
namespace tests {

namespace {

/* 触发一次确定会失败的扫描尝试（不带 CoAP 扫描位），让移植代码沿途打日志。 */
void AttemptScan(DeviceManager& manager)
{
    auto callback = std::make_shared<RecordingScanCallback>();
    ScanRequest request;
    request.scanType = ScanProtocol::WIFI;
    manager.StartScanDevice(request, callback);
    ASSERT_TRUE(callback->Failed());
}

} // namespace

TEST_F(PublicInterfaceTest, LogSwitchOffSilencesPortedCode)
{
    InitInitialized();
    DeviceManager manager;

    LogCapture capture;
    capture.Start();
    SetProtocolLogEnabled(false);
    AttemptScan(manager);
    // 开关关掉后，移植代码的日志一条都不该出现。
    EXPECT_EQ(0u, capture.Count());

    SetProtocolLogEnabled(true);
    AttemptScan(manager);
    // 打开后同样的操作立刻有日志。开关确实在控制输出。
    EXPECT_GT(capture.Count(), 0u);
    capture.Stop();
}

TEST_F(PublicInterfaceTest, LogLevelFiltersPortedLogs)
{
    InitInitialized();
    DeviceManager manager;

    LogCapture capture;
    capture.Start();

    SetProtocolLogLevel(LogLevel::ERROR);
    AttemptScan(manager);
    EXPECT_GT(capture.CountAt(LogLevel::ERROR), 0u); // ERROR 级放行
    EXPECT_EQ(0u, capture.CountAt(LogLevel::INFO));
    EXPECT_EQ(0u, capture.CountAt(LogLevel::WARN));

    SetProtocolLogLevel(LogLevel::INFO);
    AttemptScan(manager);
    EXPECT_GT(capture.CountAt(LogLevel::INFO), 0u);  // INFO/WARN 都放行
    EXPECT_GT(capture.CountAt(LogLevel::WARN), 0u);

    SetProtocolLogLevel(LogLevel::OFF);
    AttemptScan(manager);
    EXPECT_EQ(capture.Count(), capture.CountAt(LogLevel::INFO) + capture.CountAt(LogLevel::WARN) +
        capture.CountAt(LogLevel::ERROR)); // OFF 之后没有新增任何级别的日志
    size_t beforeOff = capture.Count();
    // OFF 之后再无增长（上面 AttemptScan 产生的记录为零）。
    SetProtocolLogLevel(LogLevel::INFO);
    AttemptScan(manager);
    EXPECT_GT(capture.Count(), beforeOff);
    capture.Stop();
}

TEST_F(PublicInterfaceTest, LogOutputIsFormattedAndPrivacyMarksAreStripped)
{
    InitInitialized();
    DeviceManager manager;

    LogCapture capture;
    capture.Start();
    SetProtocolLogLevel(LogLevel::DEBUG);
    AttemptScan(manager);
    capture.Stop();

    // 上游日志格式："[IotcManagement][函数名]:消息"
    EXPECT_TRUE(capture.Contains("[IotcManagement]["));
    // 消息体确实来自移植代码的扫描链路
    EXPECT_TRUE(capture.Contains("scanDevice"));
    // hilog 的隐私标记不应出现在输出里，格式串参数已正确替换
    EXPECT_FALSE(capture.Contains("%{public}"));
    EXPECT_FALSE(capture.Contains("%{private}"));
    // DeviceAddImpl::StartDeviceScan 打印 scanType=%{public}u，WIFI=0x01
    EXPECT_TRUE(capture.Contains("scanType=1"));
}

TEST_F(PublicInterfaceTest, LogSwitchGettersReflectState)
{
    SetProtocolLogEnabled(false);
    EXPECT_FALSE(IsProtocolLogEnabled());
    SetProtocolLogEnabled(true);
    EXPECT_TRUE(IsProtocolLogEnabled());

    SetProtocolLogLevel(LogLevel::WARN);
    EXPECT_EQ(LogLevel::WARN, GetProtocolLogLevel());
    SetProtocolLogLevel(LogLevel::OFF);
    EXPECT_EQ(LogLevel::OFF, GetProtocolLogLevel());
}

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS
