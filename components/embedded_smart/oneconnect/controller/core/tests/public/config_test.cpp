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
 * 键值存储根目录配置测试：根目录必须运行期可配（控制中枢=应用沙箱，测试=临时目录），
 * 且 InitDevice 把配置错误如实暴露出来。
 */

#include "test_support.h"

#include <cstdio>

namespace OHOS {
namespace IotcManagement {
namespace tests {

TEST_F(PublicInterfaceTest, KvRootDefaultsToUnwritablePathAndInitReportsIt)
{
    // 恢复编译期默认值：PC 上 /storage/data/... 不可建，InitDevice 必须失败而不是成功。
    SetKvRootDir("");
    DeviceManager manager;
    EXPECT_NE(err::kSuccess, manager.InitDevice());
}

TEST_F(PublicInterfaceTest, KvRootRejectsRelativePath)
{
    SetKvRootDir("relative/path");
    DeviceManager manager;
    EXPECT_EQ(err::kInvalidParam, manager.InitDevice());
}

TEST_F(PublicInterfaceTest, KvRootUnderRegularFileIsRejected)
{
    std::string filePath = tempDir_->Path() + "/blocker";
    FILE* file = std::fopen(filePath.c_str(), "w");
    ASSERT_NE(nullptr, file);
    (void)std::fclose(file);

    SetKvRootDir(filePath + "/oneconnect");
    DeviceManager manager;
    EXPECT_EQ(err::kKvInitFailed, manager.InitDevice());
}

TEST_F(PublicInterfaceTest, KvRootTempDirMakesInitSucceed)
{
    // 夹具已把根目录配成本用例的临时目录。
    DeviceManager manager;
    EXPECT_EQ(err::kSuccess, manager.InitDevice());
    EXPECT_EQ(tempDir_->Path(), GetKvRootDir());
}

TEST_F(PublicInterfaceTest, KvRootSurvivesReleaseDevice)
{
    DeviceManager manager;
    ASSERT_EQ(err::kSuccess, manager.InitDevice());
    ASSERT_EQ(err::kSuccess, manager.ReleaseDevice());
    // 释放核心不清空存储配置：键值持久化跨初始化存在（控制中枢重启后无需重新配对的前提）。
    EXPECT_EQ(tempDir_->Path(), GetKvRootDir());
    ASSERT_EQ(err::kSuccess, manager.InitDevice());
}

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS
