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
 * 扫描缓存凭据纪元的特征测试与清缓存契约。
 *
 * 背景（真机 2026-12-08 实证）：
 * 同一进程里「移除设备 → 重新配对（换发新 devId）」后，IotDeviceAddCache 里
 * 旧纪元条目（旧 devId 派生键）会让新凭据汇合不到连接要读的键（prod-sn 派生
 * udid）上——连接路径按 udid 读缓存（iotc_device_control_adapter.cpp），凭据
 * 标识为空则 CheckAuth 恒 1031，直到重启应用。是否踩中取决于 ①/② 应答的
 * 到达顺序（② 先到则分裂固化；① 先到则能汇合），公开接口无法强制顺序，
 * 所以这里**直接布置缓存**复刻两种顺序的拓扑（形状照 ParseToIotDeviceInfo
 * 解析出的 DeviceInfo：① 有 prod/sn/devId 无 authCodeId、**无 mac**——真实
 * 摄像头的 ① 应答即如此，其 udid 才是 prod-sn 派生（DBA03B15）；带 mac 的
 * ① 会走缓存「promote 到物理键」分支，非本台面形态；② 有 devId/authCodeId
 * 无 devInfo）。
 *
 * 为什么可以用内部头（对 CMake 里「仅布置需要内部头」约定的扩展）：动作走
 * 公开 DeviceManager::ClearScanCache（本仓库新增），断言读的正是连接路径
 * 自己读的那份缓存（GetIotDeviceInfoFromCache）。e2e 侧（unpair 场景二）按
 * 应用真实时序覆盖公开流程；本文件钉的是缓存拓扑这个无法在 e2e 里确定
 * 触达的不变量。
 */

#include "test_support.h"

#include "iotc_device_add_cache.h" /* 布置与断言：见文件头说明 */

namespace OHOS {
namespace IotcManagement {
namespace tests {

namespace {

/* 连接要读的键：① 应答的 prod-sn 派生 udid（两纪元不变——prod/sn 是设备的）。 */
constexpr const char* kPhysicalUdid = "udid-physical-prodsn";
/* ①/② 应答的其它键（各自纪元的 devId 派生 udid）。字典序保证缓存迭代时
 * ② 的自键先于物理键命中（分裂条件的构成部分）。 */
constexpr const char* kEpoch1LcUdid = "udid-epoch1-dev";
constexpr const char* kEpoch2LcUdid = "udid-epoch2-dev";

constexpr const char* kProdId = "PROD-CAM";
constexpr const char* kSn = "SN-CAM-0001";
constexpr const char* kDevId1 = "dev-epoch1";
constexpr const char* kDevId2 = "dev-epoch2";
constexpr const char* kAuthCodeId1 = "cred-epoch1";
constexpr const char* kAuthCodeId2 = "cred-epoch2";
constexpr const char* kBaseUrl = "http://192.168.137.252";

/* ① ohCloudSetup（5683）应答的形状：devInfo 带 prod/sn，deviceId 有值，
 * 无 authCodeId；udid 为 prod-sn 派生（跨纪元稳定）。 */
DeviceInfo LanAnswer(const std::string& devId)
{
    DeviceInfo info;
    info.udid = kPhysicalUdid;
    info.prodId = kProdId;
    info.deviceSn = kSn;
    info.deviceId = devId;
    info.localControlDeviceInfo.devId = devId;
    info.baseUrl = kBaseUrl;
    info.scannedProtocol = ScanProtocol::COAP;
    return info;
}

/* ② ohLocalControl（5686）应答的形状：只有凭据视角字段（devId/authCodeId），
 * 无 devInfo（prod/sn/mac 均空）；udid 为 devId 派生（纪元一换就变）。 */
DeviceInfo LocalControlAnswer(const std::string& udid, const std::string& devId,
    const std::string& authCodeId)
{
    DeviceInfo info;
    info.udid = udid;
    info.deviceId = devId;
    info.localControlDeviceInfo.devId = devId;
    info.localControlDeviceInfo.authCodeId = authCodeId;
    info.scannedProtocol = ScanProtocol::COAP;
    return info;
}

/* 复刻 IotDeviceAddAdapter::FilterScanResult 的缓存分支：在缓存里则
 * UpdateIfBetterCandidate（合并/替换），不在则 LoadToCache（自立条目）。
 * 上报分支（回调）不在本测试范围。 */
void FeedAnswer(const DeviceInfo& info)
{
    if (IotDeviceAddCache::GetInstance().IsDeviceInfoInCache(info)) {
        IotDeviceAddCache::GetInstance().UpdateIfBetterCandidate(info);
    } else {
        IotDeviceAddCache::GetInstance().LoadToCache({info});
    }
}

/* 连接路径视角的断言素材：按 udid 读缓存（CheckAuth 读的就是这份条目的
 * deviceId 与 localControlDeviceInfo.authCodeId）。 */
bool AuthCodeIdOnPhysicalEntry(std::string& outDevId, std::string& outAuthCodeId)
{
    DeviceInfo cached;
    if (!IotDeviceAddCache::GetInstance().GetIotDeviceInfoFromCache(kPhysicalUdid, cached)) {
        return false;
    }
    outDevId = cached.deviceId;
    outAuthCodeId = cached.localControlDeviceInfo.authCodeId;
    return true;
}

} // namespace

/*
 * 特征测试（钉住上游合并缺口的存在）：不清缓存、② 先于 ① 到达的换纪元
 * 重配——凭据标识永远汇合不到连接读的键上。这条用例**有意断言「坏」的现状**：
 * 将来上游把合并逻辑修好（或有人改了缓存实现），它会变绿——那说明
 * FinishRemove 里的清缓存编排可以重新评估，不是回归。
 */
TEST_F(PublicInterfaceTest, StaleEpochEntriesSplitWithoutClear)
{
    InitInitialized();

    /* 纪元 1：正常收敛（① 先建条目，② 合并进物理键——与真机首配一致）。 */
    FeedAnswer(LanAnswer(kDevId1));
    FeedAnswer(LocalControlAnswer(kEpoch1LcUdid, kDevId1, kAuthCodeId1));
    {
        std::string devId;
        std::string authCodeId;
        ASSERT_TRUE(AuthCodeIdOnPhysicalEntry(devId, authCodeId));
        EXPECT_EQ(kDevId1, devId);
        EXPECT_EQ(kAuthCodeId1, authCodeId) << "纪元 1 应正常收敛（基线）";
    }

    /* 换纪元（重配发新 devId），不清缓存，② 先到（真机 2026-12-08 的顺序）。 */
    FeedAnswer(LocalControlAnswer(kEpoch2LcUdid, kDevId2, kAuthCodeId2)); // 自立条目
    FeedAnswer(LanAnswer(kDevId2)); // 经旧纪元条目的 samePhysicalDevice 替换分支
    FeedAnswer(LocalControlAnswer(kEpoch2LcUdid, kDevId2, kAuthCodeId2)); // 自键提前返回

    {
        std::string devId;
        std::string authCodeId;
        ASSERT_TRUE(AuthCodeIdOnPhysicalEntry(devId, authCodeId));
        EXPECT_EQ(kDevId2, devId) << "① 应答的替换分支会更新 deviceId";
        EXPECT_TRUE(authCodeId.empty())
            << "上游合并缺口：新凭据标识汇合不到连接读的键（真机重连恒 1031 的根因）；"
            << "此断言变绿=缓存实现已修好，FinishRemove 的清缓存编排可重新评估";
    }
}

/*
 * 修复契约：在纪元边界调用公开 DeviceManager::ClearScanCache()
 * ——应用在移除完成（FinishRemove）时做的正是这个——之后，同样的 ② 先到
 * 顺序也能收敛：连接读的键拿到新纪元的 devId 与 authCodeId。
 */
TEST_F(PublicInterfaceTest, ClearScanCacheAtEpochBoundaryRestoresConvergence)
{
    InitInitialized();

    /* 纪元 1 同上：正常配对收敛，缓存里留下两把钥匙（物理键 + 旧 devId 键）。 */
    FeedAnswer(LanAnswer(kDevId1));
    FeedAnswer(LocalControlAnswer(kEpoch1LcUdid, kDevId1, kAuthCodeId1));

    /* 移除完成的动作：清扫描缓存（公开接口，本仓库新增）。 */
    DeviceManager manager;
    manager.ClearScanCache();
    {
        DeviceInfo stale;
        EXPECT_FALSE(IotDeviceAddCache::GetInstance().GetIotDeviceInfoFromCache(kEpoch1LcUdid, stale))
            << "旧纪元的 devId 键应已清掉";
        EXPECT_FALSE(IotDeviceAddCache::GetInstance().GetIotDeviceInfoFromCache(kPhysicalUdid, stale))
            << "物理键上的旧纪元条目应已清掉";
    }

    /* 重配（新 devId），仍用对修复最不利的 ② 先到顺序。 */
    FeedAnswer(LocalControlAnswer(kEpoch2LcUdid, kDevId2, kAuthCodeId2)); // 自立条目
    FeedAnswer(LanAnswer(kDevId2)); // 与 ② 的条目同 devId：合并分支，写回物理键
    FeedAnswer(LocalControlAnswer(kEpoch2LcUdid, kDevId2, kAuthCodeId2)); // 再来一轮 ②

    {
        std::string devId;
        std::string authCodeId;
        ASSERT_TRUE(AuthCodeIdOnPhysicalEntry(devId, authCodeId));
        EXPECT_EQ(kDevId2, devId) << "连接读的键应携带新纪元 devId";
        EXPECT_EQ(kAuthCodeId2, authCodeId)
            << "连接读的键应携带新纪元凭据标识（CheckAuth 的前置条件）";
    }
}

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS
