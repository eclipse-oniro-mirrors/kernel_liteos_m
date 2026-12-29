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

#include "iot_net_utils.h"

#include <arpa/inet.h>
#include <cstring>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <vector>

namespace OHOS {
namespace IotcManagement {
namespace {

bool StartsWith(const std::string& value, const char* prefix)
{
    size_t prefixLen = std::strlen(prefix);
    return value.size() >= prefixLen && value.compare(0, prefixLen, prefix) == 0;
}

/* 网卡优先级：无线（wlan）> 有线（eth/en）> 其它。 */
int InterfacePriority(const std::string& name)
{
    if (StartsWith(name, "wlan")) {
        return 0;
    }
    if (StartsWith(name, "eth") || StartsWith(name, "en")) {
        return 1;
    }
    return 2;
}

bool IsCandidateInterface(const std::string& name, const struct ifaddrs* item, std::string& address)
{
    if (item->ifa_addr == nullptr || item->ifa_addr->sa_family != AF_INET) {
        return false;
    }
    if ((item->ifa_flags & IFF_UP) == 0 || (item->ifa_flags & IFF_RUNNING) == 0 ||
        (item->ifa_flags & IFF_LOOPBACK) != 0) {
        return false;
    }
    char addrBuffer[INET_ADDRSTRLEN] = {0};
    const sockaddr_in* addr = reinterpret_cast<const sockaddr_in*>(item->ifa_addr);
    if (inet_ntop(AF_INET, &addr->sin_addr, addrBuffer, sizeof(addrBuffer)) == nullptr) {
        return false;
    }
    std::string text(addrBuffer);
    if (text.empty() || text == "0.0.0.0") {
        return false;
    }
    address = text;
    return true;
}

/* 默认路由一侧的本机地址：对一个公网地址做一次 UDP connect——
 * 内核按路由表挑选源地址，UDP connect 不发出任何报文——得到的地址就属于
 * 默认路由所在的网卡。没有默认路由（或内核给不出源地址）时返回空串，
 * 调用方回退到网卡优先级的规则。 */
std::string SourceAddressOfDefaultRoute()
{
    const int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        return "";
    }
    sockaddr_in destination = {};
    destination.sin_family = AF_INET;
    destination.sin_port = htons(53); /* 端口无关紧要：UDP connect 不发包 */
    std::string address;
    if (inet_pton(AF_INET, "8.8.8.8", &destination.sin_addr) == 1 &&
        connect(fd, reinterpret_cast<const sockaddr*>(&destination), sizeof(destination)) == 0) {
        sockaddr_in source = {};
        socklen_t sourceLen = sizeof(source);
        if (getsockname(fd, reinterpret_cast<sockaddr*>(&source), &sourceLen) == 0 &&
            source.sin_family == AF_INET) {
            char buffer[INET_ADDRSTRLEN] = {0};
            if (inet_ntop(AF_INET, &source.sin_addr, buffer, sizeof(buffer)) != nullptr) {
                address = buffer;
            }
        }
    }
    close(fd);
    return address;
}

} // namespace

std::string IotNetUtils::GetLocalIp()
{
    struct ifaddrs* interfaces = nullptr;
    if (getifaddrs(&interfaces) != 0) {
        return "";
    }

    /* 多个网络同时连着时优先默认路由所在网卡：发现请求的源地址与
     * 控制监听的绑定地址都出自本函数，选到与设备不通的那个网络时，组播出不去、
     * 对端也应答不到。地址须确属一张候选网卡（在跑、非回环），否则视为没有
     * 默认路由可用，走下面的优先级规则。 */
    const std::string defaultRouteAddress = SourceAddressOfDefaultRoute();

    std::string bestAddress;
    int bestPriority = 3; // 比所有候选优先级都低
    for (struct ifaddrs* item = interfaces; item != nullptr; item = item->ifa_next) {
        if (item->ifa_name == nullptr) {
            continue;
        }
        std::string address;
        if (!IsCandidateInterface(item->ifa_name, item, address)) {
            continue;
        }
        if (!defaultRouteAddress.empty() && address == defaultRouteAddress) {
            bestAddress = address; /* 默认路由的网卡：直接选定 */
            break;
        }
        int priority = InterfacePriority(item->ifa_name);
        if (priority < bestPriority) {
            bestPriority = priority;
            bestAddress = address;
        }
    }
    freeifaddrs(interfaces);
    return bestAddress;
}

} // namespace IotcManagement
} // namespace OHOS
