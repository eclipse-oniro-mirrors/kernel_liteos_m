# OneConnect 设备接入标准

Status: v1.0（2026-12-23，§3/§4/§5 三条规则拍板生效）

> 本文是设备接入标准的正本，放在 OneConnect 组件里；发给设备开发者的「OneConnect 设备接入包」按本文组装。
> 文中「包内」指接入包。包里的位置与本组件里的位置对照如下：
>
> | 接入包里 | 本组件里 |
> | --- | --- |
> | `contracts/` | `docs/contracts/` |
> | `patches/linux/`、`reference/virtual_camera/` | `device/linux/virtual_camera/`（补丁在它的 `patches/` 下） |
> | `patches/oh-small/` | 瘦设备的代码搬进本组件之后在 `device/ohos_small/patches/`，搬进来之前在摄像头项目里 |
> | `tools/controller-cli/` | `controller/core/build.sh` 生成的 `controller_cli`，在 `controller/core/build/pc/` 下 |
>
> §3 / §4 / §5 三条规则已于 2026-12-23 拍板生效，是正式规则；执行中碰到
> 问题向我们反馈修订。

## 0. 这份文档是什么

给要在我们的私有部署里接入 OneConnect 环境的**端侧设备开发者**看的接入
标准：按本文档开发的 OpenHarmony 或 Linux 设备，可以被控制中枢（控制端）发现、
配对、管理和控制。

文档分三层，本标准只占中间一层：

| 层 | 内容 | 位置 |
| --- | --- | --- |
| 官方规范 | 协议、物模型、数据类型、测试的正式定义 | OneConnect 官方 specification 仓（自行 clone） |
| **本标准（本文件）** | 我们的私有部署的接入规则：必带补丁集、身份与服务分配账本、最小义务集、验收流程 | 本组件的 `docs/device-access-standard.md`，随接入包分发 |
| 线格式契约与能力字段 | 逐条报文的字段级定义（事件、命令、身份、取图）与设备能力（物模型）字段说明 | 本组件的 `docs/contracts/`（各份契约见 `docs/README.md`；它们由控制中枢一侧与各设备项目共同维护，随接入包发布副本） |

接入包按本标准组装，包里的内容都来自本组件。规则：

- 改**线格式**（contracts/ 里任何一份的内容）：向我们提出，我们改正本后随
  新版包发布；不要按旧版继续开发。
- 改**分配**（谁拥有哪个 prodId / sid）：按 §3 / §4 的登记流程向我们申请。
- 两版包冲突时以最新版为准，不混用。

## 1. 接入后的形态

```
┌────────────── 控制面（本标准覆盖） ──────────────┐   ┌── 数据面（可选） ──┐
│ 发现：CoAP 组播 238.100.0.0，设备在 UDP 5683 应答 │   │ HTTP 取图通道       │
│ 配对：SPEKE + PIN，凭据由控制中枢签发（无云部署）      │   │ （TCP 8080 + 令牌） │
│ 控制：设备本地控服务监听 TCP 5686，AES-GCM 加密    │   │                    │
│ 上报：设备 POST CON 到控制中枢 5683 /e2eDataChange     │   │                    │
└──────────────────────────────────────────────────┘   └────────────────────┘
```

- **无云部署**：我们不部署 OneConnect 云平台，配对凭据由控制中枢生成并经官方配网
  报文（CloudSetup/v2）交付，设备只保存、不向云端核对。代价是设备侧 SDK 必须
  带 §2.2 的六枚协议补丁——官方代码的无云路径有六处必须修的问题，补丁随包
  分发。
- **第一版只接 Wi-Fi 单模设备**（蓝牙 / 星闪在组件构建里关闭）。整条验证链
  （PC 测试 + 真机联调）都只对 Wi-Fi 单模做过。
- **控制中枢一侧的兼容性承诺**：发现、配对、设备列表、在线离线（探活）、移除这些能力
  对任何按本标准接入的设备**零改动**可用——未知 prodId 在列表里显示
  「设备(prodId)」而不是报错。深度联动（事件提醒、取图页）目前按物模型逐个
  实现，新能力需要控制中枢一侧另行立项消费。

## 2. 接入路径与必带补丁

### 2.1 三条路径

| 路径 | 适用 | 做法 | 参考实现（包内） |
| --- | --- | --- | --- |
| A. OH 标准系统 | RK3568 等能跑完整 OH 的板 | 按官方 demo 构建文档把 `communication_iot_connect` 集成进源码树（`foundation/communication/iot_connect`），GN 构建。**此路径我们尚未实际验证过**，第一个走 A 的设备请把结果回报我们 | 官方仓 `docs/zh-cn/设备联动与控制/demo构建/wifi_only_rk3568.md`（自行 clone OneConnect docs 仓）；补丁取 §2.2 六枚 |
| B. OH 小型系统 | Hi3516 系等小型系统板 | SDK 补丁用包内 `patches/oh-small/` 整套；板级联网（Wi-Fi 驱动、配网）按你的板子自己解决——摄像头项目有 Hi3516 家族的完整先例，板级 runbook 需要时找我们要 | `patches/oh-small/`；接入程序结构参考 `device/linux/virtual_camera/` |
| C. Linux | 任何有 IP 栈的 Linux 设备（RK3566 等） | SDK 主仓 CMake 独立构建，`TARGET_PLATFORM=linux`（默认值）；网络由外部管理（NetworkManager 等预先配好网），SDK 的 `adapter/wifi/linux` 是「网络外部管」的桩，正好匹配；App 骨架照 `device/linux/virtual_camera/` | `device/linux/virtual_camera/`（一台最小合规设备的完整示例，含构建脚本与说明） |

**SDK 源码获取（三条路径相同）**：

```
git clone https://gitcode.com/ohos-oneconnect/communication_iot_connect.git
git checkout 71e2984        # 与我们全部验证所用的版本一致
```

- 用官方主仓，**不要用 `communication_iot_connect_8649` fork**（没有 Linux 适配层）。
- 补丁套在你自建的源码**副本**上（`device/linux/virtual_camera/cmake/prepare_sdk.sh`
  的做法：复制 → 行尾归一化成 LF → 按文件名升序 `git apply`），克隆本身保持只读。
  注意：Windows 检出的树是 CRLF，补丁按上游 LF 内容生成，套用前必须归一化。
- 路径 C 的两个已查实事实（如实告知）：Linux 路径官方无文档、无支持承诺，
  出问题要自己啃（我们已啃通并沉淀成补丁）；SoftAP 配网流程在 wifi 桩形态下
  走不了，第一版绕过（外部预先配好网）。

### 2.2 协议必带补丁（三条路径都要）

无云环境 + Wi-Fi 单模下，SDK 上游有六处必须修的问题。补丁随本包分发：

| 补丁 | 一句话 | 不带的后果 |
| --- | --- | --- |
| `0040-start-lan-services-without-cloud` | 发现与本地控两个服务不等云端授权就启动 | 无云环境两个端口永远不监听 |
| `0090-local-search-answer-authcodeid-from-stored-credential` | 发现应答回显设备已存凭据的 authCodeId | 控制端重启后的会话重建永远过不了凭据核对 |
| `0100-local-control-start-listening-after-credential-write` | 凭据写入成功即启动本地控监听 | 配对完成后设备必须重启才能被控 |
| `0110-lan-search-fix-peer-count-after-insert` | 修复 LAN peer 计数不更新 | **Wi-Fi 局域网 SPEKE 配对完全无法完成**（上游 bug，任何 Wi-Fi 设备都中） |
| `0120-restore-clears-auth-info-unconditionally` | 恢复出厂无条件清配对凭据 | 解除配对后设备不回未配对状态，移除功能失效 |
| `0130-auth-info-saved-clears-stale-revoke-flag` | 新凭据写入时清遗留 revoke 标志 | 解绑后重新配对，本地控 5686 永不再监听 |

- 每枚补丁的背景、定位过程与实测证据：`device/linux/virtual_camera/patches/README.md`（很长，值得
  读——你以后踩到类似问题时的排查地图）。
- 六枚在 `device/linux/virtual_camera/patches/` 与 `patches/oh-small/` 两套里都有（个别注释措辞有
  差异、语义一致）；**每套都是在其路径上整体验证过的成套版本，按路径整套拿，
  不要混搭**。

### 2.3 构建修正补丁（按路径选）

| 路径 | 额外必带 | 原因 |
| --- | --- | --- |
| C. Linux（CMake） | `device/linux/virtual_camera/patches/` 整套（六枚之外还有 `0010`/`0020`/`0030`/`0050`/`0060`/`0070`/`0080`） | CMake 路径官方从未编过（坏 POST_BUILD、PARENT_SCOPE 覆盖、缺源文件）；`0020`/`0030` 让 linux 适配层如实上报 STA 模式与本机 IP，否则 SDK 永远认为「未入网」，发现栈不启动 |
| B. OH 小型（GN） | `patches/oh-small/` 整套（含 `0140` + `9001`–`9004`） | 小型系统构建选了 linux wifi 适配层（`9002`），配套 `0020`/`0030`；其余是小型系统的构建修正。整套是摄像头项目在真板上验证过的 |
| A. OH 标准（GN） | 理论上仅 §2.2 六枚（从 `device/linux/virtual_camera/patches/` 取） | 官方维护的 GN 路径、ohos_standard 适配层。**未验证**，结果请回报 |

最省事的做法：路径 C 直接用 `device/linux/virtual_camera/`——它的构建脚本
（`cmake/prepare_sdk.sh`）会自动复制 SDK、套 `patches/` 整套、再编译，全套
流程已在 WSL / Linux 上反复验证。

## 3. 设备身份与登记【已拍板 2026-12-23】

设备身份的字段与 SDK 约束（字段详情与现有取值示例：`contracts/device-identity.md`）。
三个标识字段各回答一个层面的问题：**品类**（devTypeId）回答「是什么类型的设备」，
**产品**（prodId）回答「是哪家哪个产品」，**实例**（sn）回答「具体是哪一台」。
同品类的不同产品靠 prodId 区分，同产品的多台实例靠 sn（控制中枢以 udid = f(mac, sn)
区分每一台）。

| 字段 | 约束 | 说明 |
| --- | --- | --- |
| devTypeId | **恰好 4 字符** | 品类标识，**按品类登记共享**（摄像机类同为 `1414`） |
| prodId | **恰好 5 字符** | 产品标识，**每种产品一个**，不复用其他产品的取值 |
| sn | 每台实例唯一 | udid 由 mac + sn 派生，同型设备天然不同 |
| manuId / manuName / model | manuId 3 字符 | 展示字段 |
| devName / devTypeName | — | 发现应答里设备名按官方行为为空，只影响配对展示 |
| 配网 PIN | **恰好 8 字符** | 开发期统一用固定值 `01234567` |
| protType | Wi-Fi 单模 | 第一版仅此一种 |

**分配规则（2026-12-23 拍板）：**

1. **prodId 按产品分配，devTypeId 按品类分配**。每种产品登记自己的 prodId，
   不得复用其他产品的取值（样例值 `00414` 已由摄像机占用）；同品类设备共享
   品类码（同事的摄像机拿新 prodId、沿用品类码 `1414`）。
2. sn 每台实例唯一；开发期可以自定义（如 `DUCK-2026-000001`）。
3. PIN 开发期统一 `01234567`。**已知限制**：知道这个 PIN 的任何控制端都能与
   设备重新配对；私有局域网内接受，产品化时换按设备展示 PIN 的机制（另行立项）。
4. **登记流程**：把申请（所属品类——沿用账本已有的或申请新品类、prodId 拟用
   值、厂商字段、sn 规划、§4 的服务与事件清单）发给我们（联系方式见包
   README）。我们对照账本查重后回复确认值；确认值即权威取值，账本更新随新版
   包发布。**不要先写代码后申请**——prodId 写死在固件里再改很麻烦。
5. 登记后若要在控制中枢上显示友好类型名（而不是「设备(prodId)」），需要控制中枢一侧在
   类型名映射表加一行——这是**唯一**需要控制中枢一侧配合的改动，联调时向我们提。

**品类（devTypeId）账本：**

| devTypeId | 品类 | 备注 |
| --- | --- | --- |
| `1414` | 摄像机 | 沿用官方样例值（我们摄像机继承自样例；私有部署内无组件按它行为，仅作品类标记） |
| （示例）`1415` | 登记格式：品类名 | 新品类在此登记 |

**产品（prodId）账本：**

| prodId | 品类 | 产品 | 契约 |
| --- | --- | --- | --- |
| `00414` | `1414` | 摄像机（真实 + 虚拟摄像头——虚拟摄像头是同一产品的测试替身：共用产品级取值、用自己的 sn） | `contracts/device-identity.md` |
| （示例）`00415` | `1414` | 登记格式：产品名 / 厂商 / 登记日期 | 该设备与我们的约定文档 |

## 4. 物模型登记【已拍板 2026-12-23】

自定义能力按《OpenHarmony 设备统一互联 物模型技术规范》第 10 章用 `cust.` 前缀
声明差异化服务（规范在官方 specification 仓，自行 clone）。**能力三元素（服务/
特征/事件）的描述字段、官方基础能力列表、SDK 侧结构体对照见
`contracts/device-capability-model.md`**——自定义新能力前先读它。本标准在规范
之上加两条登记规则：

1. **先登记后使用**：每个 `sid` 和 `eventType` 在我们接入的设备里唯一，与 §3
   的身份登记一并申请（同一封申请里）。
2. **命名强制带域前缀**：新登记的 sid / eventType 必须形如
   `cust.<域>.<能力>`（如 `cust.robot.patrol`）；已投用的两个短名
   （`cust.detection`、`cust.unpair`）作为历史登记保留，不改。

**服务与事件登记表：**

| sid | 类别 | 归属 | 事件 / 特征 | 契约 |
| --- | --- | --- | --- | --- |
| `cust.unpair` | **公共服务** | 全体设备（§5 强制） | 特征 `unpair`（PUT 1 = 执行） | `contracts/unpair-command.md` |
| `cust.detection` | 产品服务 | 摄像头 | 事件 `cust.personPassed`（特征 eventId、timestamp） | `contracts/person-passed-event.md` |
| （新设备在此登记） | 产品服务 | — | — | 该设备与我们的约定文档 |

## 5. 最小义务集【已拍板 2026-12-23】

每台按本标准接入的设备**必须**实现以下五条（含 `cust.unpair` 与在线探活两
硬义务，2026-12-23 拍板）。只做这五条 = 控制中枢上可发现、可配对、
显示在线、可移除——即「被管理」；在此之上各自声明服务做联动。

1. **SDK 集成 + 六枚协议补丁 + 身份登记**（§2、§3）。
2. **实现 `cust.unpair` 服务**（正本：`contracts/unpair-command.md`）：
   - PUT 收到 `{"unpair":1}`：校验通过后**先返回 0**，再延迟约 1 秒调
     `IotcOhRestore()`（在 put 回调里同步恢复会在应答发出前杀掉进程）；
     其他值一律拒绝。
   - GET 恒应答 `{"unpair":0}`。PUT 处理链成功后会回读全部被写服务，GET 不应答
     会让整条 PUT 链报错、回执不发。
3. **实现 ReportAll 回调并应答至少一个服务**（`IOTC_OH_OPTION_DEVICE_REPORT_ALL_
   CALLBACK`）。⚠️ **最容易踩的坑**：控制中枢对在线设备的探活是发一条**空数组**
   `customSecData` 指令——SDK 的 `E2eCtrlMsgProcess` 对空数组的语义是「触发全量
   异步上报」（SDK 源码 `core/wifi/domain/e2e_ctl/e2e_ctl_msg.c`，注释原文
   `data为空时触发全量异步上报`），设备应答走的是你的 ReportAll 回调。**不实现
   它，设备明明在线也会被控制中枢判成离线**（探活 20 秒无回读 → 重连 → 仍无回读 →
   离线）。参考实现：`device/linux/virtual_camera/src/virtual_camera_main.c` 的
   `ReportAll`。
4. **遵守会话语义**（设备侧几乎不用做事，但要知情）：
   - 上报只发给「会话活跃」的控制端；会话活跃由第一条**成功解密的加密指令**置位
     ——控制中枢在订阅后发的探活指令就是那条指令，所以正常流程下自动满足；
   - 未配对（无活跃会话）时调上报接口无副作用，静默丢弃，不会出错、不会堆积；
   - 密集上报的排序与去重由 `seq`（SDK 注入）在控制端保证，设备侧不用管。
5. **数据面可选**：要给控制中枢送画面等大流量媒体的设备按 §7 另行接入，不在最小
   义务集内。

## 6. 指令与上报通道（通用线格式）

这一节是所有自定义命令 / 上报共用的通道约定，字段级正本在
`contracts/unpair-command.md` §2.1（指令）与 `contracts/person-passed-event.md`
§2（上报）。**设备端应用不直接组这些包**——信封、加密、`seq` 都由 SDK 完成
——但处理回调里收到的载荷是这些形状，调试时要看得懂。

**指令（控制端 → 设备）**：控制端 `SendCommand("customSecData", body)`，设备解密
后收到 `{"data": <body>, "seq": N}`。`body` 必须是**数组**，每个元素一个字符状态：

- 元素含 `data` 键 → **PUT**（写指令）：直达设备应用的 put 回调，其 `data` 即
  元素 `data` 的原文；
- 元素不含 `data` 键 → **GET**（读状态）：回读后经上报链发给控制端；
- **空数组 → 全量上报**：触发设备 ReportAll 回调（控制中枢探活用的就是它，见 §5.3）。

两个不要踩的形状坑：

- body 根为**对象**且含 `sid` 字段时，URI 会被改写成 `/<sid>` 走服务资源处理链，
  整个载荷再包一层，应用收不到直形数据——自定义命令一律用数组根；
- 命令的 errcode 应答在控制端 `SendCommand` 的返回值里**不可见**（上游语义：返回
  值只表示提交）。回执走下面的上报环。

**回执（PUT 的官方反馈环）**：PUT 成功后设备立即回读被写服务，经上报链向会话活跃
的控制端发一条 `onDeviceDataChanged` 状态变更（services 信封包着该服务当前状态）。
控制端以这条回执确认命令被受理。

**上报（设备 → 控制端）**：`{"services": [{"sid": ..., "data": {...}}], "seq": N}`。
应用层 JSON（`data` 里的字段）由各设备在自己的契约里定义，登记到 §4。

## 7. 数据面（可选）：媒体通道

控制通道只承载小 JSON，图片等媒体走独立的 HTTP 通道。现行契约（正本
`contracts/snapshot-image.md`，v3）：

- 设备在 **TCP 8080** 监听（端口不可配置），`GET /snapshot.jpg`，应答当期一幅
  完整 JPEG（建议 ≤1920×1080，`Content-Length` 必带）；
- **访问校验**：请求头 `Authorization: Bearer <令牌>`，令牌 = 以配对凭据的
  authCode 为密钥对固定文字 `oneconnect-media-token-v1` 算 HMAC-SHA256 的小写
  hex（64 字符）。令牌缺失 / 不符 / 未配对一律 `401` 并关连接；解配对后凭据清空，
  自然不再放行。设备侧参考实现：`device/linux/virtual_camera/src/snapshot_server.c`。

**新设备要送画面，需控制中枢一侧消费端一起立项**（现在的实时画面页按摄像头写死），
先在 §4 登记服务、再向我们提控制中枢一侧消费需求。

## 8. 验收（接入完成的定义）

三阶段，每阶段过了再约下一阶段：

**阶段一：被发现（冒烟，你自己跑）**

```bash
python tools/check_discovery.py --expect-prod-id <你的prodId> --expect-sn <你的sn> \
    [--expect-service <你的sid> ...]   # 可重复传多个
```

脚本默认按摄像头身份（sn `12345678` / prodId `00414` / 三个服务）校验，验收你的
设备**必须传你的登记值**。纯 Python 3 标准库，Windows / WSL 均可；多网卡且默认
路由不在设备所在网段时加 `--iface <本机该网段 IP>`。应答里应看到你登记的
prodId 和脱敏 sn（sn 折叠规则见脚本 docstring）。

**阶段二：PC 控制端全流程（不依赖控制中枢，两种方式任选）**

- **自助（推荐）**：包内 `tools/controller-cli/`（预编译，WSL / Linux x86-64，
  用法见其 README）——在一台与设备同一局域网的 WSL/Linux 机器上：

```bash
cd tools/controller-cli
LD_LIBRARY_PATH=. ./controller_cli --kv-root /tmp/controller --action scan
LD_LIBRARY_PATH=. ./controller_cli --kv-root /tmp/controller --action pair --sn <你的sn>
LD_LIBRARY_PATH=. ./controller_cli --kv-root /tmp/controller --action watch --udid <udid> --cred-in /tmp/controller.cred
LD_LIBRARY_PATH=. ./controller_cli --kv-root /tmp/controller --action unpair --udid <udid> --cred-in /tmp/controller.cred
```

- **约我们联调**：我们出控制端，你出设备，同一局域网（配对时 `--cred-out` 会
  生成凭据文件，后续动作 `--cred-in` 读回）。

过线标准：scan 看到设备 → pair ok → watch 期间从设备触发一次上报能收到
`VC-CLI event ...` → unpair 后设备回未配对（再 scan，devId 为空）→ 立即重配对
成功。同机联调注意 5683 遮挡问题（重配对前先退订，见 `contracts/unpair-command.md`
§4）。

**阶段三：控制中枢上板（真实闭环，约我们）**

设备与控制中枢在同一私有局域网，控制中枢上的应用 上人工验证：发现 → 配对 → 列表在线（探活
应答正常，即 §5.3 做对了）→ （若实现了事件 / 数据面）对应提醒与画面 → 移除 →
重新配对。

**总通过标准：换你的设备，控制中枢一侧除显示名映射（§3.5）外零改动。**

## 9. 环境与已知限制

- **网络**：必须在与控制中枢同一私有局域网（电脑热点或路由器，同子网）。**公司访客
  网络隔离客户端，不能用于联调**。Wi-Fi 漫游（同 SSID 同子网）下 CoAP over UDP
  正常。
- **固定 PIN**：见 §3.3，开发期已知限制。
- **媒体令牌明传**：令牌在每个 HTTP 请求里原样传送，局域网内截获可冒充（契约 v3
  的已记录局限，`contracts/snapshot-image.md` §4）。
- **解除配对的残留窗口**：SDK 关闭本地控 5686 监听的钩子只在网络断开时触发，解绑
  后 5686 会监听到下次断网 / 重启为止。凭据已清，无功能影响；但设备侧若有以
  「5686 在监听」为配对判据的组件（看门狗之类），要另行维护配对状态（摄像头项目
  用事件旗标解决，见 `contracts/unpair-command.md` §6）。
- **日志**：联调排障要求设备侧能看到 SDK 与接入程序的日志（方式自定：串口、
  hilog、文件均可）。

## 10. 接入流程清单

1. 读本标准 + 官方物模型规范（OneConnect specification 仓）。
2. 向我们登记（§3.4）：prodId / devTypeId / 厂商字段 / sn 规划 / 计划提供的服务
   与事件。**先登记再写代码。**
3. 取 SDK：gitcode 主仓，checkout `71e2984`（§2.1）。
4. 按路径集成（§2.3）：参考实现——路径 B/C 直接看 `device/linux/virtual_camera/`
   （它本身就是一台最小合规设备的完整示例，含 §5 全部义务的参考实现）；
   路径 A 用官方样例 + 六枚补丁。
5. 按阶段验收（§8）：阶段一自己跑，阶段二自助或约联调，阶段三约我们。
6. 深度联动（可选服务、媒体通道）：登记 + 控制中枢一侧消费立项。

## 变更记录

- 2026-12-23 v1.0：三条规则拍板生效——§3 按「品类（devTypeId，同品类共享）/
  产品（prodId，每产品一个）/ 实例（sn，每台一个）」三层模型分配，账本拆为
  品类与产品两张表；§4 新登记的 cust.* 名强制带域前缀（两个历史短名除外）；
  §5 `cust.unpair` 与在线探活（ReportAll）确认强制、开发 PIN 维持统一固定值。
  同日包 v1.1 增补：《设备能力字段说明》入包（`contracts/device-capability-model.md`），
  §0/§4 增加对它的指引。
- 2026-12-23 v0.2：转为随「OneConnect 设备接入包」分发的自助版——全部引用改为
  包内自足路径；登记与验收流程改为无库协作形态（申请-确认制、预编译验收工具）。
  事实来源与 v0.1 相同。
- 2026-12-23 v0.1：初稿（内部评审版）。事实来源：我们两个设备项目的规格 / 契约 /
  ADR、上游补丁目录说明、SDK 源码 `core/wifi/domain/e2e_ctl/e2e_ctl_msg.c`
  （空数组探活语义）。
