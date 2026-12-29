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
 * 设备发现的端到端测试。只经 DeviceManager 公共接口进入（规格的
 * 测试决定），对端是真实的虚拟摄像头进程（官方设备侧组件的构建，不 mock）。
 *
 * 用例需要真实网络栈与真实时长（一轮扫描默认 5 次×2 秒 ≈ 10 秒），因此独立
 * 成 e2e 测试目标（ctest 标签 e2e）：
 *   bash build.sh        快速回路，不含 e2e
 *   bash build.sh --e2e  一条命令全量（顺带构建虚拟摄像头，见 build.sh）
 *
 * 夹具（扫描回调、虚拟摄像头进程守卫、二进制定位）在 e2e_camera_fixture.h，
 * 各 e2e 测试共用它。
 */

#include "e2e_camera_fixture.h"

namespace OHOS {
namespace IotcManagement {
namespace tests {

class DiscoveryE2eTest : public VirtualCameraE2eTest {
};

/*
 * 场景一：局域网里没有任何虚拟摄像头在运行。扫描必须在限定时间内正常收尾：
 * 空结果、不报未处理错误、不挂死。
 */
TEST_F(DiscoveryE2eTest, ScanFinishesEmptyWhenNoDeviceIsRunning)
{
    InitInitialized();
    DeviceManager manager;

    auto callback = std::make_shared<WaitingScanCallback>();
    manager.StartScanDevice(ScanRequest(), callback);

    /* 默认扫描参数（时长 8000ms、5 轮、间隔 2 秒，每轮两个 2 秒组播窗）
     * 下约 25 秒收尾；上限放 60 秒：只有真挂死/链路断才失败，正常慢不失败。 */
    ASSERT_TRUE(callback->WaitFinished(60))
        << "扫描未在限定时间内收尾（挂死或扫描链路中断）";
    EXPECT_FALSE(callback->Failed());
    EXPECT_FALSE(callback->HasDiscovered());
}

/*
 * 场景二：局域网里有一个虚拟摄像头在运行。发起扫描应发现它，读到设备标识、
 * 类型与设备地址。名称字段按官方行为为空：LAN 发现应答
 * 不携带名称（官方行为）。
 */
TEST_F(DiscoveryE2eTest, ScanFindsRunningVirtualCamera)
{
    const std::string sn = "VC-E2E-100101";
    const std::string prodId = "00414";
    const std::string binary = VirtualCameraBinaryPath();
    ASSERT_NO_FATAL_FAILURE(AssertVirtualCameraAvailable(binary));

    VirtualCameraInstance vc(binary, sn, prodId, tempDir_->Path() + "/vc1/data",
        tempDir_->Path() + "/vc1/vc.log");
    ASSERT_TRUE(vc.WaitReady(30))
        << "虚拟摄像头未就绪：" << vc.SpawnError() << "\n实例日志末尾：\n" << vc.LogTail();

    InitInitialized();
    DeviceManager manager;

    auto callback = std::make_shared<WaitingScanCallback>();
    manager.StartScanDevice(ScanRequest(), callback);
    ASSERT_TRUE(callback->WaitDiscovered(60))
        << "扫描未发现运行中的虚拟摄像头；错误: " << callback->ErrorMsg();
    manager.StopScanDevice();

    const std::vector<DeviceInfo> devices = callback->UniqueDevices();
    ASSERT_EQ(1u, devices.size()) << "按 udid 去重后应恰好只有这一台设备";
    const DeviceInfo& device = devices.front();

    EXPECT_FALSE(device.udid.empty()) << "设备标识（udid）应为非空";
    EXPECT_EQ(prodId, device.prodId) << "类型：产品标识应与实例配置一致";
    EXPECT_EQ(ScanProtocol::COAP, device.scannedProtocol) << "发现协议应为 CoAP";
    EXPECT_EQ("VC-*101", device.deviceSn)
        << "设备序列号按官方脱敏规则折叠（前3后3）：VC-E2E-100101 -> VC-*101";
    EXPECT_TRUE(device.deviceModel.empty())
        << "官方 LAN 发现应答不带名称，名称字段应为空（2026-12-04 拍板）";
    EXPECT_FALSE(device.baseUrl.empty()) << "应答方地址应写入 baseUrl（设备地址，配对要用）";
}

/*
 * 场景三：同时运行两个虚拟摄像头实例，扫描应把两个都列出。
 * 两个实例共用 UDP 5683（SO_REUSEADDR，实测结论），对组播发现都会
 * 应答；两个 sn 的后三位不同，按官方脱敏规则（前3后3）折叠后仍可区分，
 * 设备标识互异。
 */
TEST_F(DiscoveryE2eTest, ScanListsBothRunningInstances)
{
    const std::string prodId = "00414";
    const std::string binary = VirtualCameraBinaryPath();
    ASSERT_NO_FATAL_FAILURE(AssertVirtualCameraAvailable(binary));

    VirtualCameraInstance first(binary, "VC-E2E-200201", prodId,
        tempDir_->Path() + "/vc1/data", tempDir_->Path() + "/vc1/vc.log");
    VirtualCameraInstance second(binary, "VC-E2E-200202", prodId,
        tempDir_->Path() + "/vc2/data", tempDir_->Path() + "/vc2/vc.log");
    ASSERT_TRUE(first.WaitReady(30))
        << "实例一未就绪：" << first.SpawnError() << "\n实例日志末尾：\n" << first.LogTail();
    ASSERT_TRUE(second.WaitReady(30))
        << "实例二未就绪：" << second.SpawnError() << "\n实例日志末尾：\n" << second.LogTail();

    InitInitialized();
    DeviceManager manager;

    auto callback = std::make_shared<WaitingScanCallback>();
    manager.StartScanDevice(ScanRequest(), callback);
    ASSERT_TRUE(callback->WaitUntilDiscoveredCount(2, 60))
        << "扫描未同时发现两个实例；错误: " << callback->ErrorMsg();
    manager.StopScanDevice();

    const std::vector<DeviceInfo> devices = callback->UniqueDevices();
    ASSERT_EQ(2u, devices.size()) << "按 udid 去重后应恰好两台设备";
    ASSERT_NE(devices[0].udid, devices[1].udid) << "两台设备的设备标识必须互异";
    for (const auto& device : devices) {
        EXPECT_EQ(prodId, device.prodId) << "两台实例用同一产品标识，类型应一致";
        EXPECT_FALSE(device.udid.empty());
    }
}

/*
 * 场景四：协议日志能打印发现的请求与应答（
 * 联调时定位问题）。请求侧应能看到组播目标与官方发现查询，应答侧应能看到
 * 解析出的设备信息（产品标识与脱敏序列号）。
 */
TEST_F(DiscoveryE2eTest, DiscoveryRequestsAndAnswersAppearInProtocolLog)
{
    const std::string sn = "VC-E2E-300301";
    const std::string prodId = "00414";
    const std::string binary = VirtualCameraBinaryPath();
    ASSERT_NO_FATAL_FAILURE(AssertVirtualCameraAvailable(binary));

    VirtualCameraInstance vc(binary, sn, prodId, tempDir_->Path() + "/vc1/data",
        tempDir_->Path() + "/vc1/vc.log");
    ASSERT_TRUE(vc.WaitReady(30))
        << "虚拟摄像头未就绪：" << vc.SpawnError() << "\n实例日志末尾：\n" << vc.LogTail();

    InitInitialized();
    DeviceManager manager;

    LogCapture capture;
    capture.Start();
    auto callback = std::make_shared<WaitingScanCallback>();
    manager.StartScanDevice(ScanRequest(), callback);
    ASSERT_TRUE(callback->WaitDiscovered(60))
        << "扫描未发现运行中的虚拟摄像头；错误: " << callback->ErrorMsg();
    manager.StopScanDevice();
    capture.Stop();

    // 请求侧：扫描发起 + 组播目标 + 官方发现查询
    EXPECT_TRUE(capture.Contains("ScanOhCoapDevice")) << "发现请求的发起应有日志";
    EXPECT_TRUE(capture.Contains("238.100.0.0")) << "发现请求的组播目标应有日志";
    EXPECT_TRUE(capture.Contains("ohCloudSetup")) << "官方发现查询（st=ohCloudSetup）应有日志";
    // 应答侧：解析出的设备信息（产品标识与按官方规则脱敏的序列号）
    EXPECT_TRUE(capture.Contains(prodId)) << "发现应答应带设备的产品标识";
    EXPECT_TRUE(capture.Contains("VC-*301")) << "发现应答应带脱敏后的设备序列号";
}

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS
