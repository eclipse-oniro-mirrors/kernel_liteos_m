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
 * 取本机地址（IotNetUtils::GetLocalIp）的网卡选择测试。
 *
 * 在一个网络命名空间里造两张 veth 网卡，默认路由走其中一张，断言 GetLocalIp
 * 选默认路由那一侧；去掉默认路由后断言回退到网卡优先级规则；只剩一张卡时
 * 照常选它。网卡名刻意与优先级规则对着来（不带默认路由的叫 wlan9、带的叫
 * eth9）：没有「优先默认路由」的实现在本用例里会选错，这正是 2026-12-21 起
 * 双网络开发机上发现走错网卡的回归。
 *
 * 测试边界（2026-12-24 用户确认）：本用例直测 IotNetUtils::GetLocalIp——它
 * 是移植适配层的内部函数，不是 DeviceManager 公共接口，这是对「协议核心经
 * 公共接口测」的一处记录在案的偏离：选择逻辑的因果（路由 vs 优先级）只有
 * 在受控的网卡集合上才能确定地断言，经公共接口的等价验证由发现 e2e
 * （discovery_e2e_test.cpp，对真实虚拟摄像头）承担。
 *
 * 需要真实网络栈与 root（创建命名空间），打 e2e 标签：非 root 自动跳过，
 * 验收时以 root 跑（wsl -d <发行版> -u root）。复刻 relay_rehearsal.sh 的
 * 命名空间做法。
 */

#include "iot_net_utils.h"

#include <gtest/gtest.h>

#include <sys/types.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace OHOS {
namespace IotcManagement {
namespace tests {

namespace {

constexpr char kNamespace[] = "oc-netutils-e2e";
/* 两张测试网卡与地址：wlan9 不带默认路由（优先级高），eth9 带默认路由。 */
constexpr char kWifiAddress[] = "10.71.0.1";
constexpr char kWiredAddress[] = "10.72.0.1";

/* 删除测试命名空间（清理残留与收尾共用；不存在时静默）。 */
std::string DeleteNamespace()
{
    return std::string("ip netns del ") + kNamespace + " 2>/dev/null";
}

/* 在测试命名空间里跑一条命令（Setup/用例共用同一个 ns）。 */
std::string InNamespace(const std::string& command)
{
    return std::string("ip netns exec ") + kNamespace + " " + command;
}

/* 跑一条 shell 命令；返回 system 的原始返回值（0＝成功）。 */
int RunShell(const std::string& command)
{
    const int status = std::system(command.c_str());
    return status;
}

/* 在命名空间里运行本测试二进制的探测模式，取 GetLocalIp 的返回值。
 * 失败（命名空间起不来、探测程序异常）返回空串。 */
std::string ProbeLocalIp()
{
    char self[512] = {0};
    const ssize_t len = readlink("/proc/self/exe", self, sizeof(self) - 1);
    if (len <= 0) {
        return "";
    }
    self[len] = '\0';
    const std::string command = InNamespace(std::string(self) + " --print-local-ip 2>&1");
    std::FILE* pipe = popen(command.c_str(), "r");
    if (pipe == nullptr) {
        return "";
    }
    std::string output;
    char line[256] = {0};
    while (std::fgets(line, sizeof(line), pipe) != nullptr) {
        output += line;
    }
    std::string address = output;
    const size_t end = address.find('\n');
    if (end != std::string::npos) {
        address.resize(end);
    }
    pclose(pipe);
    return address;
}

} // namespace

class NetUtilsNetnsTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        if (geteuid() != 0) {
            GTEST_SKIP() << "需要 root（创建网络命名空间）：以 root 重跑本用例";
        }
        /* 先清掉上次异常退出留下的残留。 */
        RunShell(DeleteNamespace());
        RunShell("ip link del wlan9 2>/dev/null");
        RunShell("ip link del eth9 2>/dev/null");

        ASSERT_EQ(0, RunShell(std::string("ip netns add ") + kNamespace))
            << "创建命名空间失败";
        /* 两对 veth，两端都放进命名空间（对端 up 了本端才算 IFF_RUNNING）。
         * 地址只配在本端两张卡上，对端不配地址——只当链路用：对端要是配了
         * 网关地址，那地址就成了本机地址，内核会把默认路由解析到对端网卡。 */
        ASSERT_EQ(0, RunShell("ip link add wlan9 type veth peer name v-wlan9"));
        ASSERT_EQ(0, RunShell("ip link add eth9 type veth peer name v-eth9"));
        for (const char* link : { "wlan9", "v-wlan9", "eth9", "v-eth9" }) {
            ASSERT_EQ(0, RunShell(std::string("ip link set ") + link + " netns " + kNamespace))
                << "把 " << link << " 移进命名空间失败";
        }
        ASSERT_EQ(0, RunShell(InNamespace(std::string("ip addr add ") + kWifiAddress + "/30 dev wlan9")));
        ASSERT_EQ(0, RunShell(InNamespace(std::string("ip addr add ") + kWiredAddress + "/30 dev eth9")));
        for (const char* link : { "lo", "wlan9", "v-wlan9", "eth9", "v-eth9" }) {
            ASSERT_EQ(0, RunShell(InNamespace(std::string("ip link set ") + link + " up")))
                << "拉起 " << link << " 失败";
        }
        /* 默认路由走 eth9 一侧（网关是同网段里一个没配给任何网卡的地址，
         * 连通性无关紧要：UDP connect 不发包，只要路由存在）。 */
        ASSERT_EQ(0, RunShell(InNamespace("ip route add default via 10.72.0.2")));
    }

    void TearDown() override
    {
        if (geteuid() != 0) {
            return;
        }
        RunShell(DeleteNamespace());
    }
};

/* 默认路由在 eth9（优先级低于 wlan9）：GetLocalIp 必须选默认路由一侧。 */
TEST_F(NetUtilsNetnsTest, PrefersTheInterfaceOfTheDefaultRoute)
{
    const std::string got = ProbeLocalIp();
    ASSERT_FALSE(got.empty()) << "探测程序没有返回地址（命名空间或执行失败）";
    EXPECT_EQ(kWiredAddress, got)
        << "默认路由在 " << kWiredAddress << "（eth9）一侧，选中的却是 " << got;
}

/* 没有默认路由：回退到网卡优先级规则（wlan9 优先于 eth9）。 */
TEST_F(NetUtilsNetnsTest, FallsBackToInterfacePriorityWithoutDefaultRoute)
{
    ASSERT_EQ(0, RunShell(InNamespace("ip route del default")));
    const std::string got = ProbeLocalIp();
    ASSERT_FALSE(got.empty()) << "探测程序没有返回地址（命名空间或执行失败）";
    EXPECT_EQ(kWifiAddress, got)
        << "没有默认路由时按优先级应选 " << kWifiAddress << "（wlan9），选中的却是 " << got;
}

/* 只剩一张卡：照常选中（单网卡机器的行为不变，验收第 3 条）。 */
TEST_F(NetUtilsNetnsTest, StillPicksTheOnlyInterface)
{
    ASSERT_EQ(0, RunShell(InNamespace("ip route del default")));
    ASSERT_EQ(0, RunShell(InNamespace("ip link set wlan9 down")));
    ASSERT_EQ(0, RunShell(InNamespace("ip link set v-wlan9 down")));
    const std::string got = ProbeLocalIp();
    ASSERT_FALSE(got.empty()) << "探测程序没有返回地址（命名空间或执行失败）";
    EXPECT_EQ(kWiredAddress, got)
        << "只剩 eth9 在跑，选中的却是 " << got;
}

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS

/* 探测模式：在命名空间里被 ip netns exec 调起，打印 GetLocalIp 的结果。
 * 必须在命名空间内运行，所以不能走 gtest_main 的入口，这里自带 main。 */
int main(int argc, char** argv)
{
    if (argc == 2 && std::strcmp(argv[1], "--print-local-ip") == 0) {
        std::printf("%s\n", OHOS::IotcManagement::IotNetUtils::GetLocalIp().c_str());
        return 0;
    }
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
