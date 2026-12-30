/*
 * 设备列表模型的公共接口测试（电脑版，WSL）。
 *
 * 模型是 NAPI 桥下面的纯逻辑：吃协议核心发现的 DeviceInfo 流，吐界面要的
 * JSON。协议行为依据（见 controller/core/docs/api.md「能力一」）：
 *   - NON 组播应答有盲发重传，同一设备在一轮扫描里可能被多次上报，
 *     官方把去重留给调用方——本模型按 udid 去重（应用即调用方）；
 *   - 官方 LAN 发现应答不带名称（deviceModel 恒为空串），界面按显示约定兜底（见各用例）。
 * 只测模型对外行为，不碰内部结构。
 */

#include <gtest/gtest.h>

#include <string>

#include "device_list_model.h"
#include "iotc_management_device.h"

namespace {

using OHOS::IotcManagement::DeviceInfo;

/* 虚拟摄像头的典型发现结果（e2e 锁定的字段形态）：
 * udid 非空、prodId=官方样例值 00414、deviceModel 空（官方应答不带名称）、
 * deviceSn 按官方脱敏规则折叠、baseUrl 是应答方 IP。 */
DeviceInfo MakeVirtualCamera()
{
    DeviceInfo device;
    device.udid = "e2f1a7c9d3b54082917a6c4e5f0d3a21";
    device.prodId = "00414";
    device.deviceModel = "";
    device.deviceSn = "VC-*001";
    device.baseUrl = "192.168.137.238";
    return device;
}

/* 界面 JSON 的期望值：手工按拍板的显示约定写死（独立于实现），不给实现反推。 */
constexpr char kExpectedDeviceJson[] =
    "{\"udid\":\"e2f1a7c9d3b54082917a6c4e5f0d3a21\","
    "\"prodId\":\"00414\","
    "\"typeLabel\":\"摄像头\","
    "\"displayName\":\"VC-*001\","
    "\"deviceSn\":\"VC-*001\","
    "\"baseUrl\":\"192.168.137.238\"}";

} // namespace

/* 一台设备进列表：Feed 收下，界面 JSON 六个字段齐（udid、prodId、
 * 类型名、显示名、序列号、地址），快照里它排在 devices 数组里。
 * 类型名：已知 prodId（00414=虚拟摄像头用的官方样例值）映射「摄像头」；
 * 名称列官方为空，用脱敏序列号兜底。 */
TEST(DeviceListModel, SingleDeviceJoinsListWithUiJson)
{
    OneConnectApp::DeviceListModel model;

    EXPECT_TRUE(model.Feed(MakeVirtualCamera()));
    EXPECT_EQ(1u, model.Size());

    const std::string deviceJson =
        OneConnectApp::DeviceListModel::ToJson(MakeVirtualCamera());
    EXPECT_EQ(deviceJson, kExpectedDeviceJson);

    EXPECT_EQ(model.SnapshotJson(),
        std::string("{\"devices\":[") + kExpectedDeviceJson + "]}");
}

/* 已接入设备的界面 JSON：六个显示字段之后可以再带上调用方给出的字段（设备管理用它补上
 * 连接状态）。期望值手工写死。 */
TEST(DeviceListModel, ExtraFieldsAreAppendedAsObjectMembers)
{
    const std::string json = OneConnectApp::DeviceListModel::ToJsonFields(
        "udid-1", "00414", "", "VC-*001", "192.168.137.238", "\"state\":\"online\"");

    EXPECT_EQ(std::string("{\"udid\":\"udid-1\",\"prodId\":\"00414\",\"typeLabel\":\"摄像头\","
        "\"displayName\":\"VC-*001\",\"deviceSn\":\"VC-*001\",\"baseUrl\":\"192.168.137.238\","
        "\"state\":\"online\"}"), json);
}

/* 不带额外字段时，结果与原来一样（结尾没有多余的逗号）。 */
TEST(DeviceListModel, NoExtraFieldsLeavesObjectUnchanged)
{
    const std::string json = OneConnectApp::DeviceListModel::ToJsonFields(
        "e2f1a7c9d3b54082917a6c4e5f0d3a21", "00414", "", "VC-*001", "192.168.137.238");

    EXPECT_EQ(kExpectedDeviceJson, json);
}

/* 协议允许同一设备被重复上报（NON 组播盲发重传，见 api.md「能力一」），
 * 同 udid 的重复上报不新增、不重复通知界面，列表里始终只有一台。 */
TEST(DeviceListModel, DuplicateUdidIsIgnored)
{
    OneConnectApp::DeviceListModel model;

    EXPECT_TRUE(model.Feed(MakeVirtualCamera()));
    EXPECT_FALSE(model.Feed(MakeVirtualCamera()));
    EXPECT_EQ(1u, model.Size());

    EXPECT_EQ(model.SnapshotJson(),
        std::string("{\"devices\":[") + kExpectedDeviceJson + "]}");
}

/* 序列化必须按 JSON 规范转义：字段来自网络报文，引号、反斜杠、控制字符
 * 直接拼接会产出非法 JSON（界面 JSON.parse 会失败）。期望值按 RFC 8259
 * 手工写死。 */
TEST(DeviceListModel, FieldsAreJsonEscaped)
{
    DeviceInfo device;
    device.udid = "ud";
    device.prodId = "p\"1\\2";
    device.deviceModel = "name\"quote\\slash";
    device.deviceSn = "sn\ttab";
    device.baseUrl = "ip";

    const std::string json = OneConnectApp::DeviceListModel::ToJson(device);
    EXPECT_EQ(json,
        "{\"udid\":\"ud\","
        "\"prodId\":\"p\\\"1\\\\2\","
        "\"typeLabel\":\"设备(p\\\"1\\\\2)\","
        "\"displayName\":\"name\\\"quote\\\\slash\","
        "\"deviceSn\":\"sn\\ttab\","
        "\"baseUrl\":\"ip\"}");
}

/* 两台设备都进列表，快照顺序=首现顺序。 */
TEST(DeviceListModel, TwoDevicesKeepFirstSeenOrder)
{
    DeviceInfo first;
    first.udid = "udid-first";
    first.prodId = "00414";
    first.deviceSn = "VC-*001";
    first.baseUrl = "10.0.0.1";

    DeviceInfo second;
    second.udid = "udid-second";
    second.prodId = "00414";
    second.deviceSn = "VC-*002";
    second.baseUrl = "10.0.0.2";

    OneConnectApp::DeviceListModel model;
    ASSERT_TRUE(model.Feed(first));
    ASSERT_TRUE(model.Feed(second));
    EXPECT_EQ(2u, model.Size());

    EXPECT_EQ(model.SnapshotJson(),
        "{\"devices\":["
        "{\"udid\":\"udid-first\",\"prodId\":\"00414\",\"typeLabel\":\"摄像头\","
        "\"displayName\":\"VC-*001\",\"deviceSn\":\"VC-*001\",\"baseUrl\":\"10.0.0.1\"},"
        "{\"udid\":\"udid-second\",\"prodId\":\"00414\",\"typeLabel\":\"摄像头\","
        "\"displayName\":\"VC-*002\",\"deviceSn\":\"VC-*002\",\"baseUrl\":\"10.0.0.2\"}"
        "]}");
}

/* 未知 prodId 的类型兜底：「设备(prodId)」。 */
TEST(DeviceListModel, UnknownProdIdFallsBackToGenericLabel)
{
    DeviceInfo device;
    device.udid = "ud";
    device.prodId = "99999";
    device.deviceSn = "SN-1";
    device.baseUrl = "ip";

    EXPECT_EQ(OneConnectApp::DeviceListModel::ToJson(device),
        "{\"udid\":\"ud\",\"prodId\":\"99999\",\"typeLabel\":\"设备(99999)\","
        "\"displayName\":\"SN-1\",\"deviceSn\":\"SN-1\",\"baseUrl\":\"ip\"}");
}

/* 名称与序列号都为空时显示名兜底「未命名设备」（真实应答两者皆有值，
 * 这里锁的是兜底约定本身）。 */
TEST(DeviceListModel, EmptyNameAndSnFallsBackToPlaceholder)
{
    DeviceInfo device;
    device.udid = "ud";
    device.prodId = "00414";
    device.deviceSn = "";
    device.baseUrl = "ip";

    EXPECT_EQ(OneConnectApp::DeviceListModel::ToJson(device),
        "{\"udid\":\"ud\",\"prodId\":\"00414\",\"typeLabel\":\"摄像头\","
        "\"displayName\":\"未命名设备\",\"deviceSn\":\"\",\"baseUrl\":\"ip\"}");
}

/* 清空后列表归零，重新喂设备正常工作（新一轮扫描前调用 Clear）。 */
TEST(DeviceListModel, ClearResetsListForNextScan)
{
    OneConnectApp::DeviceListModel model;
    ASSERT_TRUE(model.Feed(MakeVirtualCamera()));
    ASSERT_EQ(1u, model.Size());

    model.Clear();
    EXPECT_EQ(0u, model.Size());
    EXPECT_EQ(model.SnapshotJson(), "{\"devices\":[]}");

    EXPECT_TRUE(model.Feed(MakeVirtualCamera()));
    EXPECT_EQ(1u, model.Size());
}
