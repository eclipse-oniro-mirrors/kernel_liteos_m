# 「有人经过」事件定义（跨项目契约）

控制中枢（控制端）与摄像头（设备端）共用的
「有人经过」上报事件定义。本文档是唯一权威来源：设备端按此上报，控制端应用按此
解析，两边测试都断言这个形状。变更须双边同步修订。

## 1. 物模型归属

按《OpenHarmony 设备统一互联 物模型技术规范》：

- **服务**：`cust.detection`（自定义侦测能力服务，`cust.` 前缀按规范第 10 章声明
  差异化能力；服务含义：设备端的人员侦测能力）。
- **事件**：`eventType = "cust.personPassed"`（事件类型标识，生态内唯一，规范
  表 7 必选字段；含义：有人从摄像头画面经过）。
- **特征**：`timestamp`（本事件唯一的附带特征，可选字段规范允许）。

## 2. 线格式（局域网控制端方向）

OneConnect 局域网上报的线载荷（控制端 AES-GCM 解密后的 JSON 原文，即
`EventObserver::OnEvent` 的 `data` 参数）：

```json
{
  "services": [
    {
      "sid": "cust.detection",
      "data": {
        "eventType": "cust.personPassed",
        "eventId": "1f0a2b3c4d5e6f708192a3b4",
        "timestamp": 1767225600123
      }
    }
  ],
  "seq": 7
}
```

字段定义：

| 字段 | 位置 | 类型 | 约束 | 语义 |
| --- | --- | --- | --- | --- |
| `services` | 根 | 数组 | 每元素一个服务上报 | 协议信封，由 SDK 组包 |
| `sid` | 服务元素 | string | `"cust.detection"` | 服务类型标识 |
| `eventType` | data 内 | string | `"cust.personPassed"` | 事件类型标识（规格表 7） |
| `eventId` | data 内 | string | ≤32 字符，每次上报唯一 | 事件实例标识（规格表 7）：同一设备内区分两次经过；建议 24 字符 hex |
| `timestamp` | data 内 | 数值 | epoch 毫秒 | 事件发生时刻（设备侧时钟） |
| `seq` | 根 | 数值 | 协议注入，递增 | 传输序列号（协议层去重/排序用，应用无需处理） |

- `seq` 由设备侧 SDK 自动注入并递增，**不是**事件语义的一部分；控制端协议核心
  已按它做重放过滤（同 seq 视为重复丢弃），应用侧无需再管。
- `eventId` 供应用侧需要幂等/关联时使用；仅展示场景可忽略。

## 3. 设备端接入（摄像头项目）

SDK 公开 API：`IotcOhDevReportCharState(const IotcCharState state[], uint32_t num)`
（`interfaces/kits/oh_connect/iotc_oh_device.h`）。`IotcCharState{svcId, data, len}`
的 `data` 是序列化后的第 2 节 JSON 事件对象文本。

注册服务（进程生命周期内字符串需保持有效，静态区）：

```c
static const IotcServiceInfo g_svcInfo[] = {
    {"cust.detection", "cust.detection"},   /* svcType, svcId */
};
/* IotcOhSetOption(IOTC_OH_OPTION_DEVICE_SVC_INFO, g_svcInfo, 1); */
```

上报（人员侦测触发处调用；一次经过调一次）：

```c
static int32_t ReportPersonPassed(void)
{
    char eventId[25] = {0};
    /* 每次生成唯一实例标识（示例：随机 24 hex；单调计数同样合规） */
    FillUniqueHex(eventId, sizeof(eventId));
    char data[128] = {0};
    (void)snprintf(data, sizeof(data),
        "{\"eventType\":\"cust.personPassed\",\"eventId\":\"%s\",\"timestamp\":%lld}",
        eventId, (long long)GetEpochMs());
    IotcCharState state[1] = {{0}};
    state[0].svcId = "cust.detection";
    state[0].data = data;
    state[0].len = (uint32_t)strlen(data);
    return IotcOhDevReportCharState(state, 1);
}
```

上报去向由 SDK 决定：仅发给**会话活跃**（已配对）的控制端，POST CON 到
`<控制端IP>:5683/e2eDataChange`，AES-GCM 会话加密——未配对时无活跃会话客户端，
调用无副作用（不上网线），不需要应用侧判断。

## 4. 控制端接收（控制中枢项目）

```cpp
session->SubscribeEvent(observer);   // 配对+建会话后拿到的 ConnectSession
/* EventObserver::OnEvent(udid, eventName, data)：
 *   udid      —— 来源设备标识（控制端对上游的有意偏离，见 controller/core/docs/api.md）
 *   eventName —— "onDeviceDataChanged"
 *   data      —— 第 2 节的完整 JSON 文本（含 services 信封与 seq）
 * 应用侧解析：在 data 的 services 数组中找 sid == "cust.detection" 的元素，
 * 其 data.eventType == "cust.personPassed" 即「有人经过」，取 eventId/timestamp。 */
```

密集上报的顺序与去重由协议核心保证（seq 过滤 + 按到达顺序回调）；应用侧只需
处理每条 `OnEvent`。

**设备侧前提（实测语义，`controller/core/docs/api.md` 同述）**：设备只向
「会话活跃」的控制端上报，会话活跃由第一条**成功解密的加密指令**置位
（sessMngr 建会话不置位）。订阅后先发一条指令（载荷取**字符状态数组**
形状，见 `unpair-command.md` §2 的指令通道约定——数组形状
才会被设备受理并产生回读回执），再等上报；只订阅不发指令，上报会被设备
静默跳过。

## 5. 参考实现与测试基准

- 虚拟摄像头（本组件 `device/linux/virtual_camera/`）：`cust.detection` 服务的参考实现，
  stdin 行协议触发（`person` 单发 / `burst <N>` 连发）。
- 控制端 e2e：`controller/core/tests/public/event_e2e_test.cpp` 三场景
  （单发按本文档逐字段断言、50 连发按 seq 递增全收、未配对设备静默）。
- 两侧联调冒烟：配对建会话后设备 `person` 触发 → 控制端 OnEvent 收到
  `cust.personPassed` 事件。
