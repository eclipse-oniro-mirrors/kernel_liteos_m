# OneConnect 协议核心对外接口

协议核心（`oneconnect_core`）是控制中枢应用经 NAPI 调用的 C++ 库。它把上游
`communication_iot_management`（OpenHarmony-5.1.0-Release 分支）的 C++ 控制端
组件移植成本仓库自己的普通应用组件（理由见 docs/porting-notes.md 第一节）。本文档描述它的对外接口：
四个能力（发现设备、配对、订阅设备上报、日志开关）与初始化配置。

接口形状以官方 C++ 控制端组件为准（`interfaces/inner_kits/native_cpp/include/
iotc_device_manager.h` 与 `interfaces/inner_api/*.h`），官方 ArkTS 系统应用
（`IoTManagementService` 的 `DeviceManager.ets`）的 SDK 是同一套接口的
TypeScript 形态，作为以后 NAPI/ArkTS 封装的模板。与上游不一致的地方在
「与上游接口的差异」一节逐条说明。

## 头文件一览

| 头文件（`controller/core/include/`） | 内容 | 来源 |
| --- | --- | --- |
| `iotc_device_manager.h` | `DeviceManager`、`ConnectSession` | 上游 inner_kits 头，个别偏离（见下） |
| `iotc_management.h` | `ScanRequest`/`ScanResponse`/`AuthInfo`/`ConnectRequest` 等参数类型 | 上游 inner_api，未改 |
| `iotc_management_device.h` | `DeviceInfo` 等设备信息类型 | 上游 inner_api，未改 |
| `iotc_management_def.h` | `ScanProtocol`/`ConnectState`/`ErrorCode` 枚举 | 上游 inner_api，未改 |
| `iotc_management_callback.h` | 扫描/配对回调、`EventObserver` 等 | 上游 inner_api，`EventObserver` 有一处偏离（见下） |
| `oneconnect_log.h` | 协议日志开关 | 本仓库新增（上游无此能力） |
| `oneconnect_config.h` | 键值存储根目录配置 | 本仓库新增（上游为编译期常量） |
| `oneconnect_credential.h` | 配对凭据签发方接缝 | 本仓库新增 |

所有类型都在 `OHOS::IotcManagement` 命名空间下，与上游一致。

## 调用模型

与上游一致：`DeviceManager` 是入口，配对成功后应用持有 `ConnectSession`，
在会话上订阅上报、发指令。差异是上游应用经 samgr_lite 服务（IPC）调用协议
核心，本组件把协议核心直接编进应用进程，语义不变（上游的 IPC 边界只是
小型系统的进程隔离方式，标准系统上不存在，见 `docs/porting-notes.md`）。

```
应用（以后是 NAPI 层）
  │ InitDevice / SetKvRootDir / 日志开关
  ▼
DeviceManager ──扫描──▶ DeviceScanCallback（发现结果 / 完成 / 失败）
  │ ConnectDevice（PIN 码或凭据）
  ▼
DeviceConnectCallback ──▶ ConnectSession（每台已配对设备一个）
  │ SubscribeEvent / SubscribeConnectState / SendCommand / Release
  ▼
EventObserver / ConnectStateObserver（设备上报与状态变化）
```

## 错误码

方法返回值与回调错误码沿用上游取值（`iotc_constants.h` 与
`iotc_management_def.h`）。对外常用的几个：

| 值 | 含义 |
| --- | --- |
| 0 | 成功 |
| 1003 | 入参非法 |
| 1006 | 请求的能力未编译进来（如不带 CoAP 扫描位的扫描请求） |
| 1024 | 键值存储初始化失败 |
| 1030 | 目标设备不存在或未连接 |
| 1031 | 凭据核对不过（连接请求的凭据与设备已配对的不符） |
| 1035 | CoAP 连接失败（设备地址缺失等） |
| 1039 | 扫描发起时本机没有任何可用本地 IP（新增） |
| 1000050 | 协议核心未初始化（上游"服务无效"的进程内对应） |

`ConfigureNetwork` 的回调另有一类**进度**结果：`code=2`（`COMMON_FINISH`），
`data` 形如 `{"status":N}`（101 配网就绪 / 102 SPEKE 协商成功 / 103 凭据
交付完成），之后必然还有一次成功（code=0）或失败（其他错误码）作为最终结果。

## 能力一：发现设备

```cpp
DeviceManager manager;
manager.InitDevice();

ScanRequest request;            // duration=8000ms、scanType=ALL（默认）
manager.StartScanDevice(request, scanCallback);   // 结果经回调异步报告
manager.StopScanDevice();
```

`DeviceScanCallback`（上游同形）：

- `OnDeviceDiscovered(const std::vector<DeviceInfo>&)`：发现设备。
  `DeviceInfo` 的关键字段：`udid`（设备标识）、`deviceModel`（名称）、
  `prodId`/`subProdId`（类型）、`deviceId`、`baseUrl`（地址）。
- `OnDeviceDiscoveryFinished()`：扫描周期结束。
- `OnFailure(int32_t errorCode, const std::string& msg)`：失败。

**行为（e2e 测试锁定）**：

- 扫描链路为 CoAP 组播探测（`coap_device_scan_manager`）：每轮向
  `coap://238.100.0.0:5683/.well-known/core?st=ohCloudSetup` 发官方发现请求
  （NON），默认 5 轮、间隔 2 秒；每轮的等待窗内可收到多台设备的应答。
- `udid` 由应答内容哈希派生（无 mac 时为 `prod-sn` 分支），同一设备重复
  扫描结果稳定；`prodId`、`deviceSn`（按官方规则脱敏）、`baseUrl`（应答方
  IP，不含端口）来自应答与传输层，配对（能力二）依赖 `baseUrl`。
- **名称字段在发现阶段为空**：官方 LAN 发现应答的 `devInfo` 不携带名称
  （`model`/`devName`），`deviceModel` 解析结果恒为空串——这是官方协议行为，
  不是缺陷；应用在扫描阶段可用 `prodId` 等字段展示类型，界面上的名称由设备管理
  用序列号兜底（见 `controller/management/model/device_list_model.h` 的显示约定）。
- 对不含 CoAP 扫描位的请求（如 `scanType=ScanProtocol::WIFI`），同步回调
  `OnFailure(1006, "requested scan type not supported")`——与上游「没有
  匹配的扫描链路」行为一致。
- **本机没有任何可用本地 IP 且请求带 CoAP 扫描位时**（如冷启 Wi-Fi 未连上、
  DHCP 未分配地址的窗口），同步回调 `OnFailure(1039, "no local ip for coap scan")`
  （与上游的差异：上游静默跳过、整轮照常收尾报 0 台）。轮次中途丢 IP
  不报失败（本轮照常收尾），只有发起时就没有才报。
- 回调时序：应答在扫描的定时器线程上逐台上报；设备对 NON 组播有盲发重传，
  同一设备在一轮扫描里可能被多次上报，调用方按 `udid` 去重。
- **停止扫描不等扫描线程退出**（应用层实测）：`StopScanDevice()` 只清掉
  后面各轮的定时器，已经开始的那一轮会把自己跑完。设备的应答在停止之后才到时，
  仍会交给这一轮开始时登记的回调对象——回调对象由协议核心持有，而调用方自己的
  对象可能已经停止工作或销毁。调用方要自己挡住这些回调（控制中枢应用的做法见
  `app/README.md`「结构说明」里的回调闸门）。
- **扫描进行中再调用 `StartScanDevice`，这一次会被忽略**（日志
  `Coap scan already in progress`）。重新扫描的做法是先 `StopScanDevice()` 再
  `StartScanDevice()`，而且这两步不要与别处同样的调用交错（两步之间被别的线程
  插入一次「停、起」，就会留下一轮没人收尾的扫描）。

## 能力二：配对

配对分两步：先用 PIN 配对并交付凭据（`ConfigureNetwork`），之后（含控制中枢重启后）
用凭据建立会话（`ConnectDevice` 凭据路径）。

**第一步：PIN 配对与凭据交付**——对 CoAP 设备做 SPEKE
协商，成功后经官方配网报文 `CloudSetup/v2` 把凭据交付设备，设备存储后即进入
已配对状态（重扫可见 `deviceId` 从空变为凭据里的 devId）：

```cpp
SetCredentialIssuer(std::make_shared<LocalCredentialIssuer>());  // 控制中枢自签发
ConfigureNetworkRequest request;
request.udid = "<扫描结果里的 udid>";
request.pinCode = "<PIN 码>";
request.connectType = ScanProtocol::COAP;
manager.ConfigureNetwork(request, callback);   // BaseCallback：进度→成功/失败
```

**第二步：凭据建会话**（上游同形，e2e 锁定）：

```cpp
ConnectRequest request;
request.udid = "<扫描结果里的 udid>";
request.authInfo = { devId, authCodeId, authCode, uidHash };   // 第一步签发的凭据
request.connectType = ScanProtocol::COAP;
manager.ConnectDevice(request, connectCallback);   // 凭据核对→/.sys/sessMngr→会话
```

`DeviceConnectCallback`：`OnDeviceConnect(std::shared_ptr<ConnectSession>)`
成功（拿到会话）、`OnFailure(errorCode, msg)` 失败。PIN 路径的
`ConnectDevice`（只给 `pinCode`）与上游一致：仅做 SPEKE 协商，**不**交付凭据；
凭据交付只在上游的配网入口 `ConfigureNetwork`（曾按当时的范围移除，
后恢复并接上凭据来源接缝）。

**连接前让一轮扫描结束**（应用层实测）：`ConnectDevice` 用扫描结果里的
设备记录核对凭据。控制端每轮扫描问两个端口——5683 的发现应答带设备标识，设备
配对后 5686 的本地控制发现应答带凭据标识——协议核心把两个应答合并成一条记录，
到齐之后核对才会通过。扫描途中就发起连接，会以 1031（凭据核对不过）失败。

**凭据来源接缝（本仓库新增）**：官方流程里配对凭据由云平台
签发；第一版不部署云平台，由控制中枢自己签发。协议核心不绑死凭据来源：

```cpp
class ICredentialIssuer {
public:
    virtual bool IssueCredential(const DeviceInfo& device, AuthInfo& credential) = 0;
};
void SetCredentialIssuer(std::shared_ptr<ICredentialIssuer> issuer);   // 装配/清除
std::shared_ptr<ICredentialIssuer> GetCredentialIssuer();

/* 默认签发方：控制中枢自签发。 */
class LocalCredentialIssuer : public ICredentialIssuer { ... };
```

`ConfigureNetwork` 的取凭据次序：请求自带完整凭据（云平台路径 / 固定凭据）
则不咨询签发方；凭据字段为空则调用已装配的签发方（须先扫描到目标设备——
签发方要拿到 `DeviceInfo`），拒签或未装配以 1003 失败。签发方是进程内全局
一份、可替换的一步；以后接入 OneConnect 云平台时只换这一处，协议核心不动。

**控制中枢自签发凭据的格式**（`LocalCredentialIssuer`，字段长度受设备侧缓冲
上限约束）：`authCode` 为 16 字节随机数转 32 位小写 hex（规格 9.2.5.3 的
定长）；`authCodeId` / `devId` 为 32 位小写 hex 随机串；`uidHash` 为本机
控制端标识（PUUID，经键值存储跨重启稳定）的 sha256（64 位大写 hex，核心
`CryptoSha256` 的十六进制规范）。uidHash 绑定控制端身份：同一台控制中枢重新
签发的凭据可被设备接受，另一台控制中枢的凭据写入会被设备拒绝（uidHash 不一致）。

**凭据的保管在调用方**：协议核心不承担凭据存取职责（只缓存会话加速），
控制中枢应用（或测试 CLI）自行保管第一步签发的凭据，重启后凭它走第二步重建
会话——无需重新配对。

## 能力三：订阅设备上报

配对成功拿到的 `ConnectSession` 上订阅：

```cpp
session->SubscribeEvent(observer);        // 数据上报（如「有人经过」事件）
session->SubscribeConnectState(observer); // 连接状态变化
// ...
session->UnsubscribeEvent();              // 全部退订（或传指定 observer）
session->Release();                       // 断开连接
```

`EventObserver::OnEvent(const std::string& udid, const std::string& eventName,
const std::string& data)`：**回调携带来源设备**（udid）——这是相对上游的
有意偏离，见下节。`eventName` 为 `"onDeviceDataChanged"`（数据上报），
`data` 为上报报文（解密后的 JSON 文本）。「有人经过」事件的载荷契约
（服务/事件标识与参数）由两项目共用的 `docs/contracts/person-passed-event.md`
定义；应用侧在 `data` 的 `services` 数组里按 `sid` 取对应服务即可。
`ConnectStateObserver::OnConnectStateChanged(ConnectState)` 与上游
同形，状态是 `CONNECTED`/`DISCONNECTED`。

订阅返回值：0 成功，非 0 为失败码（如设备未连接 1030）。

**订阅后先发一条指令再等上报**（实测的设备侧语义）：设备只向
「会话活跃」的控制端上报，会话活跃由第一条**成功解密的加密指令**置位
（sessMngr 建会话本身不置位）。官方应用的顺序（订阅在前、指令在后）
天然满足；只订阅不发指令，设备侧的上报会被静默跳过。上游文档未写明
这一点，语义来自 `local_ctl_sess.c` 的接收解密链。

密集上报的顺序与去重由协议核心保证（线上 `seq` 单调过滤：重放丢弃、
新序号按到达顺序回调），应用侧逐条处理 `OnEvent` 即可，无需自行去重。
未配对设备的上报被两道闸忽略：设备侧无会话客户端则不发送（密钥亦不可
得），控制端对未知来源/无法解密的报文直接丢弃、不通知观察者。

**注意**：与上游一致，数据上报的回调在协议核心内每个会话只保留最后一个
`EventObserver`；给多个设备各建一个会话、每会话一个观察者是最稳妥的用法。

**状态**：整条链路（SPEKE 配对 → 凭据建会话 → 订阅 → 设备
主动上报 → `OnEvent` 回调）已由 e2e 验证（单发按契约、50 连发按序无丢失、
未配对设备静默），见 `tests/public/event_e2e_test.cpp`。控制端构建对
上游 libcoap 有一处宏偏离（同机 e2e 的前提），见 `docs/porting-notes.md`
第 9 节。

### 指令通道与回执（载荷对齐）

`session->SendCommand("customSecData", body)` 的 `body` 必须是**字符状态
数组**：`[{"sid":"<服务>","data":{...}}, ...]`。设备侧 `e2eCtrl` 处理链按
数组语义分发：元素含 `data` 键即写指令（直达设备应用，收到 `{...}`
原文）、不含即读指令（设备回读后经上报链发回状态）。`body` 为对象且带
`sid` 时 URI 会被改写成 `/<sid>`、走设备的服务资源处理链——那条链把整个
载荷再包一层，应用收不到直形数据，**不要用这个形状**（曾致 05 的激活
指令被设备以 -1/-131056 拒绝，见 porting-notes §10）。命令的线形状契约
（含解除配对命令）成文于 `docs/contracts/unpair-command.md` §2，两项目
共用。

**空的字符状态数组** `[]` 是「读」的特例：设备侧把它当作「上报全部服务的状态」，
不改设备状态，也不依赖设备有哪些服务。应用层用它让会话活跃、并据回读确认设备在
应答（控制中枢应用的探活，见 `app/README.md`）。

指令的**回执走订阅通道**（上游语义：`SendCommand` 返回值只表示提交）：
PUT 成功后设备立即回读该服务并向会话活跃的控制端发一条状态变更事件
（`onDeviceDataChanged`，services 信封）。应用在订阅回调里按 `sid` 观察
对应服务的状态即为命令回执——「有人经过」事件与指令回执共用同一个
`OnEvent`，按 `sid` 区分。

**解除配对（移除设备）的完整顺序**（契约见
`docs/contracts/unpair-command.md`）：

```cpp
session->SendCommand("customSecData", R"([{"sid":"cust.unpair","data":{"unpair":1}}])");
session->UnsubscribeEvent();   // 退订并停掉 5683 事件监听（语义：不再关心该设备）
session->Release();            // 删控制中枢侧设备记录（会话+缓存+持久化会话实体）
```

设备收到命令后受理（回执事件）→ 恢复出厂（清配对数据）→ 重启回未配对
状态；此后重新扫描、PIN 配对即可恢复。真机部署（控制中枢与摄像头异机）无
额外限制；**同机联调**（控制端与设备同一台机器，如本仓库 e2e）注意：
订阅后控制端自己监听本机 5683，会截胡发往该端口的重配 SPEKE 单播——
重配对前必须先 `UnsubscribeEvent()` 停掉监听（e2e 已按此顺序，
`tests/public/unpair_e2e_test.cpp` 场景二）。

## 能力四：日志开关

移植代码里的 `IOTC_LOG*` 宏（上游是 hilog）接到可替换的输出端，由对外
开关在运行期控制（联调时定位问题用）：

```cpp
SetProtocolLogEnabled(false);          // 总开关：关
SetProtocolLogEnabled(true);           // 开（默认开）
SetProtocolLogLevel(LogLevel::WARN);   // 级别门槛（默认 INFO）
SetProtocolLogOutput(myOutputFn);      // 可替换输出端（默认 stderr）
```

- `LogLevel`：`DEBUG/INFO/WARN/ERROR/FATAL/OFF`，低于门槛的日志不输出。
- 输出端函数收到的是已格式化的整行文本：`[IotcManagement][函数名]:消息`，
  上游格式串里的 `%{public}`/`%{private}` 隐私标记已剥除、参数已替换。
  输出端在日志线程里被调用，实现方自行保证线程安全；传空 `std::function`
  恢复默认 stderr。
- 编译期裁剪仍保留上游的 `IOTC_LOG_LEVEL` 宏（默认 0，全部编入）。
- libcoap（指令/会话/事件监听的传输层）的日志默认只透传 WARN 及以上；
  排查「包已到达但未派发」一类问题时，设环境变量 `ONECONNECT_COAP_LOG_DEBUG=1`
  把 libcoap 的 DEBUG 日志也接进来（经 `IOTC_LOGD`，需同时把协议日志级别
  开到 DEBUG 才可见）。

## 初始化与配置

```cpp
SetKvRootDir("/data/storage/el2/base/files/oneconnect");  // 必须在 InitDevice 前
DeviceManager manager;
manager.InitDevice();     // 0 成功；键值根目录不可用时返回 1024
// ... 使用 ...
manager.ReleaseDevice();   // 停扫描、退订、清缓存；可重复调用
```

- `SetKvRootDir`（`oneconnect_config.h`）：键值存储根目录（配对凭据、会话
  持久化落在这里）。控制中枢应用传应用沙箱内的可写目录；测试传每个用例独立的
  临时目录。**必须**在 `InitDevice` 之前调用：上游默认值
  `/storage/data/iot_management` 是小型系统路径，在控制中枢的标准系统与 PC 上
  都不可写，不配置则 `InitDevice` 直接失败（1024）。这正是"控制中枢重启后
  无需重新配对"的存储前提。
- `InitDevice` 会校验并创建根目录，把存储问题暴露在启动时刻。
- `ReleaseDevice` 之后可以重新 `InitDevice`（存储配置保留）。
- `SendCommand` 的返回值只表示提交结果（与上游一致）；指令的实际执行结果
  经订阅通道回执（见「能力三」的指令通道小节），也记录在协议日志里。

## 与上游接口的差异

| 差异 | 上游 | 本组件 | 理由 |
| --- | --- | --- | --- |
| `InitDevice`/`ReleaseDevice` 返回值 | `void`（错误只打日志） | `int32_t` 错误码 | 应用与测试必须能观测初始化成败（如存储不可用），NAPI 层需要数值结果 |
| `ConnectSession` 的订阅/退订方法返回值 | `void` | `int32_t` 错误码 | 同上；订阅失败（设备未知）必须可观测 |
| `EventObserver::OnEvent` 参数 | `(eventName, data)` | `(udid, eventName, data)` | 回调需要携带事件来源设备；上游同一观察者无法区分多台设备 |
| `DeviceManager::ConfigureNetwork` | 存在（Wi-Fi 配网；凭据靠云平台签发后由应用传入） | 存在（CoAP 设备的 PIN 配对与凭据交付入口；请求未带凭据时向已装配的 `ICredentialIssuer` 签发） | 第一版凭据由控制中枢自签发，来源经接缝可替换；Wi-Fi 配网字段留空（摄像头自行接入家庭网络） |
| 日志开关 | 无（hilog 自带开关） | `oneconnect_log.h` 四个函数 | 电脑版与控制中枢上的普通应用都要能控协议日志 |
| KV 根目录 | 编译期常量 | `SetKvRootDir` 运行期配置 | 控制中枢是应用沙箱路径、测试是临时目录，见上 |
| 凭据来源 | 应用硬编码传入 `AuthInfo` | `ICredentialIssuer` 接缝 | 凭据由控制中枢签发、来源可替换，以后接云平台不动协议核心 |
| 调用路径 | 应用 → samgr_lite IPC → 核心进程 | 应用进程内直接调用核心 | 标准系统无 samgr_lite，控制端做成普通应用 |
| `ConnectSession` 构造 | public | public（同上游） | 上游即 public；正式会话应来自 `ConnectDevice` 成功回调 |
| `DeviceManager::ClearScanCache` | 无此方法 | 新增 | 同进程「移除→重配（新 devId）」时旧纪元扫描缓存条目阻断重连（重连恒 1031）；应用在移除完成时调用，下一轮扫描自动重建 |
| 无本地 IP 时的扫描行为 | 静默跳过 CoAP 链（轮次照常收尾报 0 台） | 同步回调 `OnFailure(1039)` | 调用方需要能区分「没联网」和「联网了但没发现设备」，给用户准确提示 |

除以上各条外，方法名、参数类型、回调形状、错误码取值、报文序列化均与
上游一致（序列化与事件映射照抄上游 services 层，见 `docs/porting-notes.md`）。

## 应用接入形态（给 NAPI 层的约定）

- `liboneconnect_core.so`（arm64-v8a，`libc++_shared`）随应用打包；
- 应用启动时：`SetKvRootDir(<沙箱 files 目录>)` → `SetProtocolLog*` →
  `InitDevice`；
- ArkTS 侧接口建议对齐官方 `DeviceManager.ets` 的形状（`initDevice`、
  `startScanDevice`、`connectDevice`、`ConnectSession.subscribeEvent` 等），
  把本节的返回值偏离映射出去。
