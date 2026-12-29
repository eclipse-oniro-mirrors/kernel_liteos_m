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
 * 本机 IP 的可移植提供方（移植新增，见 docs/porting-notes.md）：
 * 上游从 core/adapter/wifi（wifi_lite C API）取本机 IP，只覆盖 Wi-Fi，
 * 电脑上也无法编译。这里改用 getifaddrs 遍历系统网卡，Wi-Fi 与以太网
 * 都能取到，电脑版与控制中枢版共用。上游的取值点是
 * WifiUtils::GetInstance().GetConnectionWifiIp()。
 */

#ifndef IOT_NET_UTILS_H
#define IOT_NET_UTILS_H

#include <string>

namespace OHOS {
namespace IotcManagement {

class IotNetUtils {
public:
    /*
     * 取本机局域网 IPv4 地址（点分十进制）。
     * 规则：跳过回环与未连通（IFF_RUNNING）的网卡；同时连着多个网络时优先
     * 默认路由所在的网卡（发现组播与控制监听都要从与设备相通的
     * 那个网络出），取不到默认路由时按无线（wlan 开头）> 有线（eth/en 开头）
     * > 其它；都取不到返回空串。
     */
    static std::string GetLocalIp();
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOT_NET_UTILS_H
