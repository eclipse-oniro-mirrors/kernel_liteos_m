# 虚拟摄像头携带的上游补丁

这里的每个补丁都由 `device/linux/virtual_camera/cmake/prepare_sdk.sh` 在构建时套用到
`communication_iot_connect` 源码树的**副本**上（副本在 `build/` 下，不入库）。
共享克隆 `D:\docs\smart_home\OneConnect\communication_iot_connect` 本身只读，
永不修改；摄像头项目要复用同一组补丁时直接复制本目录即可。

补丁按文件名升序套用。补丁按上游**仓库内容**（LF）生成；`prepare_sdk.sh` 会先把
副本的文本文件归一化成 LF（Windows 共享克隆是 CRLF 检出），再套补丁。套不上会
直接报错中止（不做模糊匹配）。每个补丁只做一件事，内容如下。

## 0010-cmake-drop-broken-postbuild-install.patch

上游顶层 `CMakeLists.txt` 末尾给 SDK 目标挂了一个 POST_BUILD 命令
`COMMAND $(MAKE) install`。`$(MAKE)` 是 make 的自动变量，CMake 的生成器
（Ninja、以及 VERBATIM 下的 Makefile）都不会展开它，实际执行的是 shell 命令
替换 `$(MAKE)` → 得到空串 → 变成无参数执行 `install`，必然报错并把整个构建
判为失败。这个 install 步骤本来就是冗余的（同文件上方已有正常的
`install(TARGETS ...)` 规则），因此整段删除，不影响任何安装能力。

## 0020-linux-wifi-adapter-report-station-mode.patch

`adapter/wifi/linux/iotc_wifi.c` 的 `IotcGetWifiMode()` 原样返回 `IOTC_OK`
（即 0 = `IOTC_WIFI_MODE_INVALID`）。`core/wifi/infrastructure/utils/wifi_net_info.c`
的 `IsNetworkConnected()` 要求模式是 `IOTC_WIFI_MODE_STATION` 才认为「已入网」，
所以原实现下 Linux 设备永远是「未入网」，依赖该判断的局域网发现 CoAP 栈永远
不会启动。桌面 Linux 的网卡等价于已加入现有局域网的 STA，补丁让适配层如实上报。

## 0030-linux-network-adapter-report-real-network.patch

`adapter/wifi/linux/iotc_network.c` 原为纯桩：`IotcGetLocalIp()` 返回成功但不
填任何地址，`IotcGetNetworkState()` 恒返回 1。补丁用 `getifaddrs()` 取第一个
非回环、已启用的 IPv4 地址作为本机 IP，并据其有无上报网络状态；`IotcGetMacAddr`
维持桩实现（只有连云路径用到 MAC，发现链路不用）。与 0020 一起，使
`IsNetworkConnected()` 在桌面 Linux 上返回真实值，`LAN_SEARCH` 服务启动时即可
拉起组播 CoAP 栈（监听 0.0.0.0:5683、加入组播组 238.100.0.0）。

## 0040-start-lan-services-without-cloud.patch

官方实现里，`局域网发现`（LAN_SEARCH）与`本地控制`（LOCAL_CONTROL）两个服务
只在云状态机拿到云端 authcode 之后才启动（`core/wifi/application/cloud/m2m_cloud_fsm.c`
的 `M2mCloudFsmHandleAuthcodeResp`）。本仓库第一版不部署云平台，
设备到不了云，这两个服务的端口就永远不会打开。

补丁在 `sdk/oh_connect/api/iotc_oh_wifi.c` 的 `EventBusStartWifiSvcCallback`
（Wi-Fi 主服务启动回调）末尾直接启动这两个服务，其余云端逻辑不动。安全性：
两个 CoAP 栈的启动都有位图幂等保护（`lan_search_coap_stack.c` 与
`local_ctl_coap_stack.c` 的 `*_CTX_COAP_SVR_STARTED`），云端可用时云端路径再次
启动也无副作用；`local_ctl_svc.c` 仍然只在「已绑定 + 已入网」时才真正监听
5686 端口，所以未配对设备不会暴露本地控制面。这是调研记录
`docs/research/pairing-credential-delivery.md` 第 4 节给出的最小改动位置
（「在 EventBusStartWifiSvcCallback 增加两个 ServiceProxyStartService 调用」），
与摄像头项目需要携带的改动是同一个。

## 0050-log-header-drop-conflicting-iotcprintf-macro.patch

`adapter/include/iotc_log.h` 里无条件定义了宏 `IotcPrintf(...)`（do/while
打印包裹），而 printf 日志后端 `adapter/log/printf/iotc_log.c` 又定义了同名
静态函数 `static void IotcPrintf(const char *fmt, ...)`。函数定义会被
函数式宏在预处理期展开，导致该编译单元直接报语法错误——CMake 的 Linux
构建只选 printf 日志后端，官方只维护 GN 构建，这条路径从未被编过；而全仓库
里 `IotcPrintf` 只有这个 .c 在用（宏无人引用）。补丁从公共头文件删掉这个
死宏，保留 .c 里的函数实现，日志行为不变。

## 0060-config-revoke-add-missing-endif.patch

`core/device/config/config_revoke.c` 里 `#if IOTC_CONF_KV_SUPPORT` 没有
对应的 `#endif`（上游合并遗留），任何配置下这个文件都无法通过预处理。补丁
在受控代码块结束处补上 `#endif`，语义即官方代码自身写明的那段（清空
authInfo 只在 KV 支持时做）。

## 0070-cmake-fix-parent-scope-source-list-accumulation.patch

`sdk/oh_connect/api/CMakeLists.txt` 与 `sdk/oh_connect/biz/CMakeLists.txt`
都是「一次无条件 set(PARENT_SCOPE) + 多次条件 set(PARENT_SCOPE)」的结构。
CMake 的 `set(... PARENT_SCOPE)` 只写父作用域、不更新本作用域，因此后面的
条件 set 展开时读到的是**旧值**，把前面无条件 set 写进父作用域的源文件
（`iotc_oh_connect.c`、`iotc_oh_device.c`、`iotc_oh_option.c`）整个覆盖掉，
最终链接产物里根本没有这些公共 API 文件。补丁把本文件内的所有 set 改成
只在本地累计，文件末尾一次性写回父作用域，四处并列的 if/endif 不再互相覆盖。

## 0080-cmake-add-missing-sources.patch

设备侧 SDK 的 CMakeLists 相对官方 GN 清单（`core_*.gni`）缺了一批源文件，
Wi-Fi 单模下缺任何一个都直接链接失败。逐项对照补齐：

- `core/infrastructure/service/`：`iotc_svc_ble.c`（GN 无条件编译它；
  云状态机 `m2m_cloud_fsm.c:276` 无条件调用 `BleSvcProxyStopAdv()`）
- `core/wifi/application/cloud/biz/`：`m2m_cloud_authcode.c`、
  `m2m_cloud_dev_mgr.c`、`m2m_cloud_psk.c`、`m2m_cloud_response.c`
- `core/wifi/infrastructure/transport/socket/`：`trans_socket_tcp.c`
- `core/wifi/infrastructure/utils/`：`base64_codec.c`、`coap_sess_utils.c`
- `core/wifi/application/cloud/link/sess/CMakeLists.txt`：漏了整个 tcp
  会话目录，补编 `tcp/m2m_cloud_tcp_sess.c`

`iotc_svc_sle.c` 不补：SLE 相关调用在 `#ifdef IOTC_CONF_SLE_SUPPORT` 里，
默认不编。

## 0090-local-search-answer-authcodeid-from-stored-credential.patch

`core/wifi/application/local_control/local_ctl_coap_api.c` 的
`CreateLocalSearchRespJson`（ohLocalControl 发现应答）里，authCodeId 原取自
**云端上下文副本**（`M2mCloudContext.authCodeInfo`，无符号化为一串 0）。
官方流程里云端在场时它与已存凭据一致；但无云部署下云端上下文
永远为空，控制端 `ConnectDeviceByAuth` 的凭据核对（扫描应答的 authCodeId
对比配对时下发的）永远过不去，重启后的会话重建因此不可能。

补丁把应答字段改为回显**设备已存配对凭据**（`DevAuthInfo.authCodeId`）的
同一字符串——控制端配对时下发什么，核对时就比什么。云端在场时两者本就
相等，官方行为不变；摄像头项目同样需要携带。

## 0100-local-control-start-listening-after-credential-write.patch

官方流程里，设备收到控制端经 CloudSetup/v2 交付的凭据并写入成功后，
配对即成立（设备侧的 `DEV_BIND_STATUS_BIND` 标志置位），但 5686 本地控
监听的启动靠**云端授权/网络事件**触发（`local_ctl_svc.c` 只订阅
UPLINK_REGISTERED 与 NET_CONNECT）。无云部署下云端事件永远不来——
配对完成后设备必须重启才能建立会话。

补丁分三处（一件事：凭据写入成功即启动本地控监听）：

- `interfaces/kits/common/iotc_event.h`：事件枚举末尾追加
  `IOTC_SDK_AILIFE_EVENT_DEV_AUTH_INFO_SAVED`（追加在尾部，不动既有值）；
- `core/device/service/dev_svc_auth_setup.c`：`DeviceServiceRecvAuthInfo`
  写入成功后同步发布该事件（BLE/SLE 通道写入成功时同样无害）；
- `core/wifi/application/local_control/local_ctl_svc.c`：启动事件匹配表
  加上该事件——处理函数仍按官方条件把关（已绑定+已入网才真正监听），
  CoAP 栈启动有位图幂等保护。

云端可用时该事件只是多一次幂等启动，无副作用；摄像头项目同样需要携带。

## 0110-lan-search-fix-peer-count-after-insert.patch

`core/wifi/application/lan_search/lan_search_peer_mngr.c` 的 `LanSearchCreatePeer`
把新 peer 插入哈希表后**不更新 `curPeerNum`**，而 `LanSearchGetPeer` 在
`curPeerNum==0` 时直接判「无 peer」提前返回（`lan_search_sess.c` 收包预
处理按 IP 查 peer 全靠它）。后果：SPEKE 首个 REQ 建立 peer#1 后计数仍为
0，后续每个报文（SPEKE 确认）按 IP 查 peer 必然扑空，`LanSearchCoapSpekeHandler`
转而销毁重建 peer（协商上下文连同盐值一并更换），控制端按旧盐算出的确认值
在设备侧校验永远失败——**Wi-Fi 局域网的 SPEKE 配对因此完全无法完成**。

补丁在插入成功后同步计数（与同文件 `LanSearchDestroyPeer`、local_control
的 `LocalControlClientInsert` 的既有做法一致，一行修复）。定位过程（
2026-12-04）：双侧差分探针证明控制端 DL 派生链与设备规格逐字节一致后，设备侧
时序显示每个后续包都触发「peer remove → 新建上下文 → 校验失败」，1 REQ +
1 确认 + 4 次任务层重发恰好对应设备侧 6 次建 peer、5 次校验失败。BLE/SLE
通道不经此 peer 管理器，官方线上从未暴露。摄像头项目必须携带（否则其 Wi-Fi
配对路径同样卡死）。

## 0120-restore-clears-auth-info-unconditionally.patch

`core/device/config/config_revoke.c` 的恢复事件回调里，清除配对凭据
（`ConfigClearAuthInfo`）原版包在 `#if IOTC_CONF_KV_SUPPORT` 里、且仅对
BLE/SLE_ONLY 组合类型执行——**该宏全上游无人定义（死宏：grep 全仓库仅此
一处出现，任何 GN/CMake 构建都不定义它），清除块从未编进任何产物**，即
Wi-Fi 设备的恢复出厂从来不清配对凭据（也解释了上游缺 `#endif` 为何从未
暴露：0060 补上后该块才真正参与编译）。

补丁去掉死宏门与组合类型门，无条件清 auth info。无云部署的
「解除配对」正靠 `IotcOhRestore` 走到这里——凭据存活则设备并不回未配对：
auth info 的 DEVICE_ID 键（`ConfigSaveAuthInfo` 写入、与 login 共键）同时
是绑定标志（`IsDeviceBinded`）与本地控搜索应答的门
（`LocalCtlCoapSearchHandler` 读不到 auth info 就不应答）。官方云在场时此
清除亦无害：云端删设备（`m2m_cloud_dev_del.c`）已清共键 DEVICE_ID
（解绑），凭据键只是懒遗留，下次绑定时被覆盖。定位（2026-12-05，
实测证据：旧版补丁只去掉组合门、保留死宏门时，恢复「成功」返回 0 但凭据
原样存活、设备应答仍带 devId）；摄像头项目必须携带（其「被控制中枢移除后回到
未配对」依赖此补丁）。

## 0130-auth-info-saved-clears-stale-revoke-flag.patch

`core/device/service/dev_svc_auth_setup.c`：`IotcOhRestore` 先置 revoke
标志再恢复，官方云流程里该标志由云端 revoke 应答清理（`m2m_cloud_fsm.c`），
无云部署无人清——**恢复后重新配对，`GetBindStatus` 读出 REVOKE 而非
BIND**，本地控 5686 的启动把关（`local_ctl_svc.c`）要求 BIND，永不再监听，
重配的会话重建必死。

补丁在新配对凭据写入成功时清遗留 revoke 标志（`ClearRevokeFlag`，须在
0100 的绑定事件**之前**执行——事件处理方按 BIND 状态把关）。新凭据到达
本身意味着新绑定成立，遗留 revoke 状态已被取代；官方云流程里该标志在
任何 LAN 重配对之前已被云端清掉，行为不变。清标志失败只告警不阻断
（凭据已写入，为清标志而判配对失败更糟；且 ClearRevokeFlag 的失败路径
是配置存储写失败——那场合凭据写入早就先失败了，实际不可达）。
定位（2026-12-05）；摄像头项目必须携带。


