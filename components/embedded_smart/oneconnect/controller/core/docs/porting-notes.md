# 移植记录：上游控制端组件 → oneconnect_core

上游来源：`communication_iot_management`，分支 `OpenHarmony-5.1.0-Release`
（本机只读克隆 `D:\docs\smart_home\OneConnect\communication_iot_management`）。
选型结论见 `docs/research/controller-codebase-choice.md`；ArkTS 系统应用
`IoTManagementService` 不作移植基础、仅作接口设计参考的原因也在该文档。

移植原则：**保留上游的文件名、目录布局与许可头，改动只发生在明确定义的
适配点上**，便于与上游逐文件比对。下文三部分：没搬什么、改了什么、
新增了什么。

## 一、没搬什么（与理由）

| 上游路径 | 不搬的原因 |
| --- | --- |
| `services/`（client + service + samgr 封装） | 依赖 samgr_lite 与 ipc_lite，只存在于小型系统；标准系统上控制端是普通应用。调用路径改为进程内直连 `core/connect_adapter`（`src/iotc_device_manager.cpp`），语义与上游 IPC 层一致 |
| `core/adapter/ble/`、`core/home_base/ble/`、`core/device_add/ble/`、`core/device_mgr/ble/`、`core/home_base/speke/transfer/ble/` | 蓝牙不在第一版范围（摄像头走 Wi-Fi/以太网）。上游本身用 `IOTC_BLE_SUPPORT` 隔离，我们的构建不定义该宏，这些目录整体不参与编译 |
| `core/adapter/wifi/`（`iot_wifi_manager`、`wifi_utils`） | 封装的是 wifi_lite C API：标准系统普通应用拿不到，电脑上无法编译。其中"取本机 IP"的职责由新增的 `core/adapter/net`（getifaddrs）接替，见下文 |
| `core/device_add/wifi/`（softAP 扫描、Wi-Fi 配网管理器） | 这是给设备配 Wi-Fi 的 softAP/配网流程；本场景摄像头自行接入家庭网络，控制中枢不给设备配网。从中搬入了 `coap_device_scan_manager` 与 `wifi_device_manager`（去 softAP，见第七节），其余不搬 |
| `core/device_mgr/coap/src/iotc_wifi_control_manager.cpp` | softAP 配网的控制端实现（连上设备的软 AP 再发 CloudSetup），同样在范围外。`device_manager_impl` 与 `connect_adapter` 里对它的引用都由 `IOTC_WIFI_SUPPORT` 隔离，不定义即不编译 |
| `interfaces/inner_kits/native_cpp/src/iotc_device_manager.cpp` | 它调用 services 层的 `IotManagementServiceClient`；由我们的 `src/iotc_device_manager.cpp` 替代（职责相同、落点不同） |
| `core/adapter/kv/backend/iotc_kv_backend_utils.cpp` | utils_lite 文件后端，仅小型系统用；我们用 posix 后端 |
| 上游 `test/iot_management_demo/` | 设备侧联调 demo（Hi3516 场景，依赖 wifi/hilog），不搬；等价用法见 `tests/public/` |

## 二、改了什么（逐处）

改动都带 `移植适配` / `移植新增` 注释标记，可用
`grep -rn "移植适配\|移植新增" controller/core` 复查。

### 1. 日志：hilog → 可替换输出端

- **文件**：`common/utils/include/iotc_log.h`（上游同路径同名文件）。
  上游宏体调 `HILOG_*`；改为调本组件的 `IotcLogOutput()`。宏名
  （`IOTC_LOGD/I/W/E`、连上游的 `IOTLOGF` 拼写都保留）、级别常量、编译期
  `IOTC_LOG_LEVEL` 裁剪结构（默认 0）不变。
- **行为**：`%{public}`/`%{private}` 是 hilog 的隐私标记，不是 printf
  语法；输出前在运行期把标记剥掉、保留标准转换符（`%{public}d` → `%d`），
  然后 vsnprintf。行格式保持上游的 `[IotcManagement][函数名]:消息`。
- 因此不能给 `IotcLogOutput` 加 gcc 的 printf format 属性（格式串非纯
  printf），与 hilog 宏的处境相同。

### 2. 键值存储根目录：编译期常量 → 运行期可配

- **文件**：`core/adapter/kv/backend/iotc_kv_backend_posix.cpp`：
  `PosixInit` 里的 `IOTC_KV_ROOT_DIR` 直接引用改为经 `IotcKvGetRootDir()`
  （运行期值优先，编译期宏作默认值保留，默认值与上游相同）。
  另加 `IotcKvPrepareRootDir()`（建目录校验，供 `InitDevice` 用）。
- 对外入口 `SetKvRootDir/GetKvRootDir`（`oneconnect_config.h`）。
  控制中枢传应用沙箱路径、测试传临时目录（见 `docs/api.md`）。

### 3. 本机 IP：wifi_lite 专用取值 → getifaddrs 通用提供方

- **新增**：`core/adapter/net/include/iot_net_utils.h` +
  `src/iot_net_utils.cpp`。`IotNetUtils::GetLocalIp()` 用 getifaddrs 遍历
  网卡，取非回环、已连通（IFF_RUNNING）的 IPv4 地址；同时连着多个网络时
  优先默认路由所在的网卡（对公网地址做一次不发包的 UDP connect，取内核
  选出的源地址；双网卡开发机上组播曾从与设备不通的那个网络发出），
  取不到默认路由时回退无线（wlan*）优先、有线（eth*/en*）次之。这同时覆盖了
  上游文档承认的"以太网场景取不到本机 IP"的缺口（上游
  `iot_management_eth_support` 只加 CoAP 编译，扫描/本机 IP/上报监听仍依赖
  `IOTC_WIFI_SUPPORT`）。
- **测试**：`tests/public/net_utils_e2e_test.cpp`直测
  `GetLocalIp` 的网卡选择——这是「测试只经对外接口」的一处记录在案的偏离
  （选择逻辑的因果只有在受控的网卡集合上才能确定地断言；经公共接口的等价
  验证由发现 e2e 对真实虚拟摄像头承担）：网络命名空间里两张 veth、默认路由
  走其一，断言选默认路由一侧；无默认路由回退优先级；单卡照常。需要 root。
- **改点 1**：`core/adapter/coap/coap_client.cpp` 的 `CreateSession`——
  组播会话绑定本机 IP 的块原先在 `#ifdef IOTC_WIFI_SUPPORT` 里调
  `WifiUtils::GetConnectionWifiIp()`，改为无条件用提供方（注释保留原逻辑
  出处）。非组播路径不变（不绑定，系统自选路由）。
- **改点 2**：`core/device_mgr/coap/src/iotc_base_control_manager.cpp` 的
  `SubscribeCoapEvent`——上报监听绑定的本机 IP 原先同样在
  `IOTC_WIFI_SUPPORT` 下取，无 Wi-Fi 支持时直接报"Wi-Fi support is
  unavailable"失败；改为用提供方，失败信息改为"local IP is unavailable"。
  同函数里 softAP 场景的 `GetGatewayIpForTarget` 特例（依 ssid/mac 找设备
  网关）随 softAP 流程一并删除，上报来源 IP 回落到 `device.baseUrl`。

### 4. 对外头文件（`include/`，与上游 inner_api/inner_kits 的差异）

- `iotc_management.h`、`iotc_management_def.h`、`iotc_management_device.h`
  原样搬入。
- `iotc_management_callback.h` 原样搬入，仅一处偏离：
  `EventObserver::OnEvent` 增加 `udid` 首参（回调需要携带来源设备，
  理由与用法见 `docs/api.md`「与上游接口的差异」）。该类型上游只有
  inner_kits 层使用，不影响移植核心。
- `iotc_device_manager.h`（上游 inner_kits 头）按 `docs/api.md` 的差异表
  修改：`InitDevice/ReleaseDevice/Subscribe*/Unsubscribe*` 返回 `int32_t`，
  删除 `ConfigureNetwork`。其余形状不变。

### 5. 进程内装配层（取代 services）

- **新增**：`src/iotc_device_manager.cpp`。逐行对照上游：
  - 请求序列化照抄 `services/client/iotc_management_service_client.cpp`
    （`ConnectRequest`→JSON、`SendCommand`→JSON）；
  - 扫描实体参数照抄 `services/service/iotc_management_server.cpp`
    （`mScanCount=5`、`mScanInterval=2000`）；
  - 订阅事件码→事件名的映射照抄 `services/service/
    iotc_management_callback_proxy.cpp` +
    `services/client/iotc_subscribe_callback_stub.cpp`（1006450→
    `onDeviceDataChanged`、1006451→`onConnectStateChanged`，负载
    `{"newStatus":N}` 解析），进程内不再包一层 IPC JSON；
  - "未初始化"沿用上游客户端的 `ERR_CODE_SERVICE_INVALID`（1000050）。
- 与上游语义的两处有意差异（`docs/api.md` 差异表也有）：`InitDevice`
  顺带校验键值根目录（尽早暴露存储问题）；`ReleaseDevice` 做进程内清理
  （停扫描、停上报服务端、清缓存/会话表），上游客户端的 `Uninit` 只断开
  IPC 代理，因为核心在另一进程。`SendCommand` 在进程内同步提交（上游
  服务端起线程提交，为的是不阻塞 IPC 线程；进程内无此顾虑），返回值
  仍是"仅提交结果"，指令结果与上游一样记录在日志里。

### 6. 构建：GN → CMake

- 上游 `iot_management.gni` 的特性宏：只定义 `IOTC_COAP_SUPPORT`
  （蓝牙、Wi-Fi 宏不定义）。KV 用 posix 后端。
- 第三方依赖与官方在 OH 5.1 上的编法一致，直接按其 GN 清单编源码：
  - libcoap：`third_party/libcoap/BUILD.gn` 的 27 个 `.c`（含
    `coap_hashkey.c`——上游清单里有、不可漏），宏
    `COAP_USER_DEFAULT_PORT=5684`；**不定义**
    `COAP_SUPPORT_SOCKET_BROADCAST`（与上游构建的刻意偏离，理由见
    第 9 节——上游构建定义它）。不用 libcoap 自带的 autoconf/cmake
    （其 CMake 会探测 TLS 等）。该克隆自带预生成的
    `include/coap3/coap_config.h`，与 OH 构建一致。
  - mbedtls：`third_party/mbedtls/mbedtls.gni` 的 `LIBRARYFILES` 清单
    （92 个 `library/*.c`）+ 上游标准系统的 include 目录。不用其自带
    CMake：它要拉 `framework` 子模块，浅克隆里没有（`cmake/mbedtls.cmake`）。
  - libsec（bounds_checking_function）：`libsec_src.gni` 全清单。
  - cJSON：单文件。
- 两套目标共用同一份 `CMakeLists.txt`：PC（WSL gcc + Ninja）与控制中枢
  arm64（OH native SDK clang + `ohos.toolchain.cmake`），见 `README.md`。

### 7. 扫描链路接入

搬入 `core/device_add/wifi/` 的两个文件，CoAP 组播发现链路由此接通：

- **`coap_device_scan_manager.{h,cpp}`**：上游形状保留，适配两处——
  1. `Scan()` 的联网前提：原 `WifiUtils::GetInstance().HasConnectedToWLAN()`
     （wifi_lite）改为 `IotNetUtils::GetLocalIp()` 非空（与第 3 节同一思路）；
  2. 移植新增三处日志：`ScanOhCoapDevice`/
     `ScanOhLocalControlCoapDevice` 打印发现请求的目标（组播地址与查询串），
     `onDeviceDiscovered` 打印解析出的设备（udid/prodId/sn/baseUrl）。
- **`wifi_device_manager.{h,cpp}`**：上游此文件同时编排 softAP 扫描与 CoAP
  扫描；softAP 部分（`ScanWifiDevice`/`StartNextWifiScan`/`OnWifiScanCompleted`
  与 `addSoftApScanManager_`、`iot_wifi_manager.h` 依赖）不搬，
  保留 CoAP 扫描的编排（重试计数、间隔定时器、收尾通知）。类名与文件名
  保留上游原名便于比对。
- **门控宏（`device_add_impl.{h,cpp}`）**：上游把 CoAP 扫描挂在
  `IOTC_WIFI_SUPPORT` 下；本仓库改为 `IOTC_WIFI_SUPPORT || IOTC_COAP_SUPPORT`
  ——后者是本仓库唯一定义的特性宏。
- **`coap_client.cpp` 的两处行为适配**：
  1. `BuildCoapResponse` 把应答方 IP（`remoteIp`）作为 `messageList` 第二个
     元素放入——上游 `LocalCoapClient::Get` 靠它向应答 JSON 注入 `baseUrl`
     （设备地址），但上游从不放入第二元素，机制即失效，发现结果 `baseUrl`
     恒空、配对（`ConnectDeviceByPinCode`）因无地址直接失败；
  2. `ProcessResponseLoop` 组播请求在等待窗口内**持续收集所有应答**，不再
     首应答即退出——libcoap 每次 io 处理只读一个数据报，上游首应答退出
     会把同网络第二台设备的应答随会话销毁丢弃（且应答顺序固定时重试也
     救不回），双设备发现因此不可能。单播请求保持上游
     行为。RFC 7252 第 8 节即组播多应答语义。
- **`local_coap_client.cpp` 的等待窗适配**：组播发现的等待窗上限钳到 2 秒
  （与扫描间隔一致）。官方 builder 的 5 秒会让每轮扫描阻塞 ~10 秒
  （5683+5686 两个组播窗），5 轮近一分钟才收尾；2 秒窗足够覆盖同网段
  设备的应答，慢设备由轮间重试兜底。

### 8. 配对入口接入

`src/iotc_device_manager.cpp` 补上上游公开层缺的 `ConfigureNetwork`：
序列化照抄上游 `services/client/iotc_management_service_client.cpp` 的
`StartConfigureNetwork`（键：udid/pinCode/wifiSsid/wifiPwd/connectType/
authInfo{authCodeId,authCode,uidHash,devId}），适配层与回调透传同上游；
`include/iotc_device_manager.h` 的「删除 ConfigureNetwork」注释相应回归。
本仓库新增的一步接在其前面：请求凭据字段为空时向已装配的
`ICredentialIssuer` 签发（02 定义的接缝，须先扫描到目标设备——签发方
契约要求 `DeviceInfo`；自带完整凭据则不咨询，保持上游行为）。
`LocalCredentialIssuer`（默认签发方，凭据格式见 docs/api.md）在
`oneconnect_credential.{h,cpp}` 实现。

本单另有两处标记「移植适配」的行为修正（均为上游缺陷，代码处有注明）：

- **配网应答的业务错误码提升**（`iotc_coap_control_manager.cpp` 的
  `StartCoapConfigNet` 收尾）：设备对 CloudSetup/v2 回 `{"errcode":N}`
  （凭据写入被拒时 N≠0），传输层只认 CoAP 2.xx，上游把拒绝当成功、
  凭据交付成败对调用方不可见。适配为把载荷 errcode 提升为配对结果，
  设备侧错误码原样透传。
- **KV 存储感知根目录变更**（`core/adapter/kv/iotc_kv.{h,cpp}`）：
  设备信息库等长生命周期存储在首次使用时绑定当时的根目录，
  `SetKvRootDir` 换根后（测试每个用例一个临时根）仍指向旧根、旧根被
  清理后读写必然失败。适配为每个操作前比对当前根，变更即重建后端
  上下文并重载键索引（`EnsureBackendReadyLocked`/`InitBackendLocked`）。

凭据核对（`ConnectDeviceByAuth` 的 CheckAuth）与 sessMngr 建会话链路
（`/.sys/sessMngr`，5686 端口，PUUID 选项 2056）均为上游原码，无改编；
能通的前提在设备侧——虚拟摄像头携带的四枚补丁
`device/linux/virtual_camera/patches/0040/0090/0100/0110`（各枚原理见其 README，
其中 0110 是上游 `lan_search_peer_mngr.c` 的 peer 计数缺陷修复：不修则
SPEKE 确认报文按 IP 查 peer 必然扑空、上下文连带盐值被重建，Wi-Fi 局域网
配对完全无法完成；控制端差分探针证明本仓库的 DL 派生链与设备规格逐字节
一致后定位）。

测试基建：`tests/public/e2e_camera_fixture.h`（扫描回调/虚拟
摄像头守卫抽成共享头，发现与配对两套 e2e 共用）；`tests/public/
controller_cli.cpp`（独立进程扮演另一台控制端/控制中枢重启后的新进程，
`--kv-root` 决定控制端身份——PUUID 及其派生的 uidHash 都来自它；也是
06 上板前手动联调的雏形）。测试断言仍只走公开回调与独立字面值
（`err::` 常量，见 test_support.h）；`pairing_test.cpp` 为布置需要把
设备放进发现缓存而引入了一个内部头（`iotc_device_add_cache.h`，CMake
与文件头均有注明），断言不依赖它。

### 9. 事件上报接入

上报链路本身（`e2eDataChange` 监听、来源 IP→udid 映射、AES-GCM 解密、
`seq` 单调去重、1006450→`OnEvent`）是 02 期随核心搬入的上游原码，本单
以 e2e 打通整条链路。两处关键发现与适配：

- **设备侧「会话活跃」门（上游语义，无代码改动，`docs/api.md` 已写明）**：
  设备只向会话活跃的控制端上报，该状态由第一条**成功解密的加密指令**
  置位（`local_ctl_sess.c` 的 RecvDecrypt 链尾 `ClientSessActiveUpdateAddr`），
  sessMngr 建会话不置位。官方应用的「订阅在前、指令在后」顺序天然满足；
  只订阅不发指令则上报被设备静默跳过（`send local report 0/0/1`）。
- **控制端 libcoap 宏偏离（`CMakeLists.txt` 有注明）**：OH 补丁给 libcoap
  加了「源地址=本机任一网卡地址即丢弃」的防护（`coap_session.c` 的
  `is_loopback_packet`，宏 `COAP_SUPPORT_SOCKET_BROADCAST` 下生效）。
  真机部署（控制中枢与摄像头异机）该防护对控制端永不触发，但本仓库 e2e 的
  虚拟摄像头与控制端同在 WSL 一台机器上，上报源地址恰为本机地址、被
  静默丢弃（包已 recvfrom、五次 CON 重传全无应答；strace + tcpdump 定
  位）。适配：控制端构建不定义该宏。它在本组件只额外控制广播能力
  （`coap_is_bcast`/`SO_BROADCAST`/客户端 `bind_to_device`），控制端的
  libcoap 使用全部是单播（指令/会话/事件监听），无使用方。

辅助改动：`coap_server.cpp` 的 libcoap 日志诊断开关（环境变量
`ONECONNECT_COAP_LOG_DEBUG=1`，默认 WARN，见 `docs/api.md` 能力四）；
`e2e_camera_fixture.h` 的虚拟摄像头进程加 stdin 管道（触发设备侧行协议
`person`/`burst <N>`，见 `device/linux/virtual_camera/src/virtual_camera_main.c`）；
`e2e_pairing_fixture.h`（配对/会话基座自 pairing_e2e_test.cpp 抽出共享，
`ConnectResultWaiter` 同时留存会话对象供订阅）。

「有人经过」事件的线载荷契约成文于仓库根 `docs/contracts/person-passed-event.md`
（两项目共用，摄像头项目的 05 引用它）：服务 `cust.detection`、事件
`cust.personPassed`、`eventId`（每次上报唯一 ≤32 字符）、`timestamp`
（epoch 毫秒），经 `IotcOhDevReportCharState` 上报，`seq` 由协议注入。
虚拟摄像头是该契约的设备侧参考实现。

## 10. 解除配对与指令载荷对齐（设备侧半边）

**指令载荷的根因（05 遗留的解）**：`GetCommandBuilder`（上游原码）把
`SendCommand("customSecData", body)` 的 body 包成 `{"data":<body>,"seq":N}`
POST 到设备。body 为数组时 URI 保持 `/e2eCtrl`，设备侧 `E2eCtrlMsgProcess`
按数组分发（元素含 `data` 键=PUT、不含=GET），应用 put 回调收到 `{...}`
原文——**这是 customSecData 的正确形状**（上游互操作缺口：官方生态走云端
通道，本地数组形状无人完整走过）。body 为对象且含 `sid` 时 URI 改写为
`/<sid>` 走 `LocalCtlSvcCoapHandler`——它把整个载荷再包一层，应用收不到
直形（05 的 −1）；data 传对象非数组则 `IotcJsonGetArraySize` 报
`IOTC_ADAPTER_JSON_ERR_TYPE`（05 的 −131056）。**控制端核心零改动**——
数组 body 的构造路径（Parse 数组根/sid 取空/URI 保持默认）现成可用。
契约成文于 `docs/contracts/unpair-command.md` §2（两项目共用）。

PUT 成功后设备**回读**（应用 GET 回调）并经上报链向会话活跃控制端发状态
变更事件（官方反馈环）；回读要求 GET 回调覆盖所有可 PUT 服务
（`MdlUpdateCharStates` 对 NULL 零容错）。

**解除配对（`cust.unpair`/`{"unpair":1}`）**：设备 put 回调校验后返回 0
（应答+回执先落地），延迟线程调公开 API `IotcOhRestore` 清配对数据、
以进程退出模拟重启（真机由摄像头项目在 reboot 钩子里真重启）。
`IotcOhRestore` 对 Wi-Fi 单模有上游缺口，两枚新补丁补齐（与
0040/0090/0100/0110 同批，摄像头项目须携带）：

- `0120`：恢复事件无条件清 auth info（原版仅 BLE/SLE_ONLY 清；auth info
  的 DEVICE_ID 键同时是绑定标志与本地控应答的门，不清则设备不回未配对）。
- `0130`：新凭据写入时清遗留 revoke 标志（否则重配后 GetBindStatus 读出
  REVOKE，5686 永不再监听、会话重建必死；官方云流程靠云端清，无云无人清）。
  恢复事件里 `RevokeEventWifiInfoCallback` 清 Wi-Fi 信息后调
  `IotcFwkNotifyReset` 退主循环——订阅顺序在 config 之后的恢复动作可能
  被截断，故清键（auth/revoke）都以「尽早、不依赖事件循环」为准。

**同机部署的 5683 遮挡**（mirrored 网络模式实测）：控制端订阅后自听本机
5683，发往本机 5683 的**单播**（重配的 SPEKE POST）会被它截胡（自答
4.04，设备收不到）。真机异机部署无此问题；同机 e2e 在重配对前先
`UnsubscribeEvent()`（停监听，`UnsubscribeCoapEvent` 会 Stop+释放
CoAP 服务器）。

**e2e 对并行设备的健壮性**：发现应答里只有**脱敏 sn**（官方折叠规则：
len≥13 → 前3+`*`+后3；应答里无完整 sn，配对前其它字段区分不了实例）。
各场景实例 sn 的末三位互异且避开 `001`（外来默认实例 VC-2026-000001
折叠为 `VC-*001`）；夹具 `ScanFirstDevice` 按脱敏形态匹配
（`MaskedSnForDiscovery`），`controller_cli` 的 pair 加 `--sn` 同则。
发现 e2e（03）的计数断言仍要求网线无外来设备（串行跑 ctest 时仅联调
实例是风险）。另：条件变量等待谓词在持锁状态执行，谓词内不得再锁同一
互斥锁（曾致 `WaitForDeviceSn` 自死锁，已拆无锁谓词助手）。

新增：`tests/public/unpair_e2e_test.cpp`（三场景：命令链路+回执+恢复退出、
重启后可发现可重配、非法特征值被拒）；`VirtualCameraInstance::WaitExited`；
`CollectingEventObserver`（含 `WaitForSid`/`RecordsOfSid` 按服务过滤）与
`PairAndConnect`/`camera_` 上移进 `e2e_pairing_fixture.h`；
`controller_cli` 加 `unpair` 动作与 `--sn`。05 的 `event_e2e_test.cpp`
激活步骤同步换成数组形状（其遗留指名给 07+）：激活指令现在设备侧成功，
产生一条开关回读上报进观察者（官方反馈环），S1/S2/S3 改按 sid 过滤与
计数。设备身份取值约定成文于 `docs/contracts/device-identity.md`（摄像头
项目请求 2 的第三项）。

## 11. 无本地 IP 时扫描报失败

**问题**：上游 `WifiDeviceManager::ScanCoapDevice` 无本地 IP 时由
`CoapDeviceScanManager::Scan`（`coap_device_scan_manager.cpp` 的
`GetLocalIp().empty() → return`）**静默跳过每一轮**，不报任何失败；整轮
扫描只靠倒计时定时器收尾（该定时器与 IP 无关），调用方最终看到
「扫描完成、发现 0 台」——「网络根本没起来」这件事无从分辨（实测中查清：
控制中枢关 Wi-Fi 后接口配置上的 IP 残留导致连静默跳过都踩不到；
真·无 IP 的窗口是冷启未拿到 DHCP 那几秒，或 Wi-Fi 关闭后接口 DOWN）。

**补丁（最终落点）**：`src/iotc_device_manager.cpp`（我们的装配层，
`DeviceManager::StartScanDevice` 入口）检查 `IotNetUtils::GetLocalIp()`，
为空即同步回调 `OnFailure(IOTC_SCAN_ERR_NO_LOCAL_IP=1039,
"no local ip for coap scan")` 并返回，整轮不开。失败立即到达；轮次**中途**
丢 IP 不报失败（那轮照常收尾）——只有「发起时就没有」才报。落点刻意
避开移植的扫描链：

- **第一版放在 `WifiDeviceManager::ScanCoapDevice`（已回退）**，上板验收
  （2026-12-09 09:08）实证其重入缺陷：链内的 `ScanAdapter::OnFailure`
  会先调 `StopDeviceScan()`——同步复位 `totalScan_`——正在跑的
  `StartDeviceScan` 随后走到「`totalScan_ == 0`」的「无匹配扫描链路」
  兜底，**再补一条 `OnFailure(1006)`**；应用一轮收到两条失败事件
  （1039+1006），界面被后者覆盖，显示成「扫描类型不支持」。装配层入口
  直接回调调用方，不经适配器，单条失败、零重入，且 `wifi_device_manager.cpp`
  保持与上游逐行一致（移植面零新增）。
- 应用侧 `Index.ets` 按 1039 把提示换成「当前未打开 Wi-Fi」。

`iotc_constants.h` 新增 `IOTC_SCAN_ERR_NO_LOCAL_IP = 1039`（CommonConstants
系列续号；上游无此码）。行为差异已记 `docs/api.md`「与上游接口的差异」
与「能力一」。电脑版 e2e 无法覆盖（测试机恒有 IP），上板验收。

## 12. 移除设备时清扫描缓存

**问题（上游逻辑缺陷，本仓库新增编排修复）**：`IotDeviceAddCache`（上游
`communication_iot_management`）是进程内扫描暂存，不感知凭据纪元。同一
进程里「移除设备 → 重新配对（换发新 devId）」后，旧纪元条目（旧 devId
派生的 udid 键）仍留在缓存里：新 devId 的 5686 应答（带新 authCodeId、无
devInfo）首次到达时与旧条目全不匹配、自立条目；5683 应答（有 prod/sn、无
authCodeId）每轮经 `samePhysicalDevice` 替换分支把连接要读的键（prod-sn
派生 udid）覆盖成裸条目；此后 5686 应答在地图迭代里先命中**自己**的键
（`IsSameCoapDevice` 合并分支提前返回），凭据标识永远汇合不到连接读的
条目上——`CheckAuth` 恒空、重连每轮 `ret 1031`，直到重启应用（缓存清零
后同路径立即通过；应答到达顺序决定是否踩中，① 先到则能汇合，② 先到则
分裂固化——真机 2026-12-08 实证）。

**修复**：新增公开方法 `DeviceManager::ClearScanCache()`（上游无此方法，
`docs/api.md` 差异表），控制中枢应用在移除完成（`device_controller.cpp` 的
`FinishRemove`，两条移除路径的共同漏斗）时调用。清空后下一轮扫描自动重建
干净拓扑，对 ①/② 到达顺序免疫（等价「重启应用即恢复」的机理）。不修
`IotDeviceAddCache` 的合并逻辑本身（上游代码，改合并语义风险更大；如果
上游将来修好，编排层的清理也无害）。代价：清的是全缓存——恰有另一台设备
同时在配对时，它的首次连接会失败一次、下轮自愈（本应用单设备台面碰不到）。

新增 `tests/public/scan_cache_test.cpp`：缓存拓扑在测试里直接布置（公开
接口无法强制「② 先于 ①」的到达顺序，见上），动作走公开
`ClearScanCache`，断言凭据汇合；同文件含一条「不清缓存则分裂」的
特征测试，钉住上游合并缺口的存在（将来上游修好它会红，提示编排层清理
可撤）。unpair e2e 场景二同步按应用真实时序插入 `ClearScanCache`。

## 三、新增了什么（上游没有的）

| 文件 | 作用 |
| --- | --- |
| `common/utils/iotc_log_output.cpp` | 日志输出端（开关/级别/替换输出/隐私标记剥除），第 1 节 |
| `core/adapter/kv/backend/iotc_kv_root.{h,cpp}` | 根目录运行期配置 + 预检，第 2 节 |
| `core/adapter/net/{include,src}/iot_net_utils.*` | 本机 IP 提供方，第 3 节 |
| `include/oneconnect_log.h` + `src/oneconnect_log.cpp` | 日志开关对外接口 |
| `include/oneconnect_config.h` + `src/oneconnect_config.cpp` | 键值根目录对外接口 |
| `include/oneconnect_credential.h` + `src/oneconnect_credential.cpp` | 配对凭据签发方接缝与默认签发方（第 8 节） |
| `src/iotc_device_manager.cpp` | 进程内装配层，第 5 节 |
| `tests/public/e2e_camera_fixture.h` | e2e 共享夹具：扫描回调/虚拟摄像头进程守卫（第 8 节；stdin 触发管道见第 9 节） |
| `tests/public/e2e_pairing_fixture.h` | 「配对→会话」e2e 基座：等待器/记录型签发方/通用步骤（第 9 节） |
| `tests/public/controller_cli.cpp` | 控制端 CLI：另一台控制端/控制中枢重启的进程载体，06 手动联调雏形 |
| `tests/public/` | 公共接口测试（googletest），只经对外接口 |

## 已知限制（后续任务接走）

- 事件上报链路已通（见第九节）；`seq` 去重按会话独立、会话重建
  后重新计序（设备侧 sendSeq 初始化自新建会话），应用侧如需跨会话幂等
  用事件载荷里的 `eventId`（契约见 `docs/contracts/person-passed-event.md`）。
- 配对与建会话已接入（见第八节），e2e 覆盖到 WSL 内进程间
  （组播/单播均不出 WSL，NAT 限制）；真机局域网验证
  留待后续任务。开发网络：控制中枢↔摄像头两个热点客户端间实测全通
  （BoardHub 可用），限制只在「PC 本机↔热点客户端」方向（Windows ICS
  主机方向问题，摄像头项目 2026-12-04 实测）——PC 上跑的虚拟摄像头
  联调走有线/主路由不受影响。
- 发现已接入（见第七节），但对端验证覆盖的是组播路径
  （238.100.0.0/5683 与 238.101.0.0/5686）；上游 `device_add/wifi` 里的
  legacy 广播地址（255.255.255.255）路径，C++ 组件的 `Scan()` 本就没有
  对应分支，按官方 C++ 组件行为，不补。
- 官方 LAN 发现应答不带名称字段，`deviceModel` 恒为空（如实接受，见 `docs/api.md`「能力一」）。
- `EventObserver` 在协议核心内每会话只保留最后一个观察者（上游行为），
  多设备请用多会话（`docs/api.md`）。
