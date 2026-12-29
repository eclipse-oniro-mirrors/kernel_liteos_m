# 设备能力字段说明（物模型）

本文件回答「一台设备的**能力**怎么描述、字段有哪些」：三个能力元素（服务/特征/
事件）的描述字段、官方基础能力列表、SDK 侧实际进代码的字段、能力在线上的呈现。

设备的**身份**字段（prodId/sn/…）见 `device-identity.md`，不在本文。

> 字段定义的规范正主是官方《OpenHarmony设备统一互联 物模型技术规范》
> （specification 仓，自行 clone）。本文是摘编 + 面向本私有部署的落地对照，
> 冲突时以官方规范为准，并回报我们修订本文。

## 1. 三个能力元素

| 元素 | 角色 | 举例 |
| --- | --- | --- |
| 服务 Service | 一组特征构成的逻辑/物理能力单元，指令与回读的单位 | `switch`（开关服务）、`cust.unpair`（解除配对） |
| 特征 Characteristic | 信息或能力的最小承载单元，带类型与读写属性 | `on`（0/1）、`unpair`（数值） |
| 事件 Event | 运行期间主动上报的特定类型信息 | `cust.personPassed`（有人经过） |

## 2. 描述字段（摘自官方规范表 6 / 表 2 / 表 7）

### 2.1 服务

| 字段 | 必选 | 约束 | 语义 |
| --- | --- | --- | --- |
| `serviceType` | 是 | String ≤64，生态内唯一 | 服务类型标识 |
| `serviceId` | 是 | String ≤32，设备内唯一 | 服务实例标识（报文里指定特征隶属哪个服务） |
| `characteristics` | 是 | 列表 | 该服务支持的全部特征 |

### 2.2 特征

| 字段 | 必选 | 约束 | 语义 |
| --- | --- | --- | --- |
| `characteristicName` | 是 | String ≤128，物模型内唯一 | 特征名称 |
| `characteristicType` | 是 | String ≤32 | 数据类型（见下） |
| `method` | 是 | `R` / `W` / `RW` | 读写标识 |
| `max` / `min` / `step` | 否 | 数值型有效 | 值域与步进 |
| `decimalDigits` | 否 | float 有效 | 小数位数 |
| `maxLength` | 否 | string 有效 | 最大长度 |
| `enumList` | 否 | 枚举/数值有效 | 取值列表（元素：`enumVal` ≤16 必选，`descCh`/`descEn` ≤128 可选） |
| `unit` | 否 | 数值有效 | 单位（官方表 5：`%`/`s`/`℃`/`m`…） |

数据类型（官方表 3）：`bool` / `int32` / `uint32` / `uint8` / `uint16` / `enum` /
`float` / `string`。

### 2.3 事件

| 字段 | 必选 | 约束 | 语义 |
| --- | --- | --- | --- |
| `eventType` | 是 | String ≤64，生态内唯一 | 事件类型标识 |
| `eventId` | 是 | String ≤32，每次上报实例唯一 | 事件实例标识 |
| `characteristics` | 否 | 列表 | 事件附带的特征 |

### 2.4 JSON 承载

官方建议能力全貌用 JSON 描述，各表「英文名称」即 JSON 标签。样例（规范 §6.4
洗衣机样例节选）：

```json
{
  "services": [
    {
      "serviceId": "switch",
      "serviceType": "binarySwitch",
      "characteristics": [
        { "characteristicName": "on", "characteristicType": "enum",
          "method": "RW",
          "enumList": [ { "enumVal": "0", "descCh": "关" },
                        { "enumVal": "1", "descCh": "开" } ] }
      ]
    }
  ]
}
```

## 3. 基础能力与自定义扩展

- **基础能力**（官方规范 §7/§8/§9）：跨设备通用的特征/服务/事件清单，优先复用。
  要点：服务有 `devInfo` / `ethInfo` / `wifiInfo` / `btInfo` / `os` / `cpu` / `gps` /
  `switch`（开关，特征 `on`）/ `restart`（重启休眠，特征 `restart`）；特征有
  `on` / `restart` / `peerConnectStatus` / `firmware.version` 等；事件有 `faultEvt`
  （故障上报，特征 `fault.code` 必选）。完整清单查规范原文。
- **自定义扩展**（规范 §10）：差异化能力在名称前加 `cust.` 前缀声明。本私有部署
  的登记规则见标准 §4——**新登记强制长名** `cust.<域>.<能力>`（两个历史短名
  `cust.detection` / `cust.unpair` 除外），先登记后使用。

## 4. SDK 侧的字段（实际进代码的部分）

⚠️ **关键落差**：SDK 运行时登记的服务只有**两个字段**（`svcType` / `svcId`）；
特征的元描述（类型/读写/枚举/单位…）**不进 SDK 代码**，属于文档层的东西——线上
只传 `{sid, data}`（data 为特征值 JSON）。所以第 2 节的字段定义写在哪？写在
**你自己的能力契约**里（见第 6 节），这就是已有的契约存在的原因。

SDK 结构体（`interfaces/kits/common/iotc_prof_def.h`，三路径通用）：

```c
typedef struct { const char *svcType; const char *svcId; } IotcServiceInfo;  /* 服务注册 */
typedef struct { const char *svcId; const char *data; uint32_t len; } IotcCharState;  /* 上报/回读载荷 */
```

设备信息结构体 `IotcDeviceInfo` 全字段（身份字段详情与登记规则见
`device-identity.md`，下表补齐其未列的字段）：

| 字段 | 语义 | 备注 |
| --- | --- | --- |
| `sn` / `prodId` / `devTypeId` / `manuId` / `manuName` / `model` / `devName` / `devTypeName` | 身份字段 | 见 `device-identity.md`（prodId 恰 5 字符、devTypeId 恰 4 字符、manuId 3 字符） |
| `subProdId` | 子产品标识 | 可选；本部署未登记使用 |
| `fwv` / `hwv` / `swv` | 固件 / 硬件 / 软件版本 | 可选展示字段 |
| `protType` | 协议类型（`IotcProtType` 枚举） | 本部署一律 Wi-Fi 单模（`IOTC_PROT_TYPE_WIFI`） |

## 5. 能力在线上的呈现

| 场合 | 呈现 | 备注 |
| --- | --- | --- |
| 发现应答 | `services` 数组，每项的 `st` 字段 = 服务类型标识 | 控制端扫描时能看到你注册的全部服务（`tools/check_discovery.py` 的 `--expect-service` 校验的就是它） |
| 指令（PUT/GET） | 数组元素 `{"sid": <serviceId>, "data": <特征值 JSON>}` | put/get 回调按 `svcId` 分支处理；形状坑见标准 §6 |
| 上报 | `{"services": [{"sid": <serviceId>, "data": {...}}], "seq": N}` | `IotcCharState` 的 `data` 即元素 `data` 的原文 |

通道细节与语义（回执环、seq 去重）见标准 §6；本私有部署仅有的两条既有线上
契约：`person-passed-event.md`（事件型）、`unpair-command.md`
（特征值型）。

## 6. 新增一个能力的流程

1. **查基础列表**（§3）：开关/重启/故障上报这类通用能力直接用基础服务，不要自造。
2. **命名并登记**：`cust.<域>.<能力>`，按标准 §4 与身份登记一并申请。
3. **写你自己的能力契约**（字段定义的落地处）：照已有的契约的结构——
   物模型归属（sid/eventType/特征）→ 线格式（字段表 + JSON 例）→ 设备端接入
   （回调代码）→ 控制端流程 → 参考实现与测试基准。契约即第 2 节字段定义的
   权威载体，双方按它开发与断言。
4. **实现**：SDK 对接参考 `device/linux/virtual_camera/src/virtual_camera_main.c`
   （服务注册表 `g_svcInfo`、put/get 分支、`IotcOhDevReportCharState` 上报）。
