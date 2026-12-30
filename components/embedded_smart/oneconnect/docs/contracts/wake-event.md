# 「唤醒上报」事件定义（跨项目契约）

控制中枢（控制端）与摄像头（设备端）共用的
唤醒上报事件定义。本文档是唯一权威来源：设备端按此上报，控制端应用按此
解析，两边测试都断言这个形状。变更须双边同步修订。

接口约定的来源是控制中枢项目的分工文档（语音部分），本契约与其一致；解释性的决定单独标注。

## 1. 物模型归属

按《OpenHarmony 设备统一互联 物模型技术规范》：

- **服务**：`cust.voice`（自定义语音能力服务，`cust.` 前缀按规范第 10 章声明
  差异化能力；服务含义：设备端的语音交互能力——检测唤醒词、采集音频、播放回复）。
- **特征**（只读，布尔）：`mic`（有没有麦克风）、`speaker`（有没有扬声器）。
  控制中枢在选定设备之后、向它请求音频上行之前读这两个特征，决定回复语音在哪里播放
  （分工文档 3.3 节）。
- **事件**：`eventType = "cust.wake"`（事件类型标识，生态内唯一；含义：设备检测到
  唤醒词）。
- **特征**：`wakeId`、`score`、`loudness`、`timestamp`（本事件的附带特征）。

## 2. 线格式（局域网控制端方向）

OneConnect 局域网上报的线载荷（控制端 AES-GCM 解密后的 JSON 原文，即
`EventObserver::OnEvent` 的 `data` 参数）：

```json
{
  "services": [
    {
      "sid": "cust.voice",
      "data": {
        "eventType": "cust.wake",
        "wakeId": "1f0a2b3c4d5e6f708192a3b4",
        "score": 88.5,
        "loudness": 40,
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
| `sid` | 服务元素 | string | `"cust.voice"` | 服务类型标识 |
| `eventType` | data 内 | string | `"cust.wake"` | 事件类型标识 |
| `wakeId` | data 内 | string | ≤32 字符（解释性决定，同「有人经过」的 eventId），一次唤醒内不变 | 唤醒实例标识：控制中枢按 (设备, wakeId) 把同一次唤醒的重发去掉；建议 24 字符 hex |
| `score` | data 内 | 数值 | ≥ 0（解释性决定） | 唤醒分数：设备侧唤醒引擎给这次唤醒的置信程度 |
| `loudness` | data 内 | 数值 | ≥ 0（解释性决定） | 唤醒词那一段的音量 |
| `timestamp` | data 内 | 数值 | epoch 毫秒 | 事件发生时刻（设备侧时钟） |
| `seq` | 根 | 数值 | 协议注入，递增 | 传输序列号（协议层去重/排序用，应用无需处理） |

- `seq` 由设备侧 SDK 自动注入并递增，**不是**事件语义的一部分。重发的每份数据
  有新的 `seq`，所以协议核心的重放过滤挡不住重发，去重按 `wakeId` 做（见第 4 节）。
- `score` 与 `loudness` 的取值范围不约定：不同设备的唤醒引擎尺度可能不同，控制中枢
  选定时的处理见第 4 节。

**重发**（分工文档 3.3 节）：第一份在检测到唤醒词时立即发出。发出后 1 秒内控制中枢没有
连上（连上指控制中枢向它请求音频上行，见 3.3 节），就发第二份；再过 0.4 秒发第三份。
一共最多 3 份，也就是三份发出的时刻是 0、1.0、1.4 秒，之后放弃这次唤醒。控制中枢连上
之后不再重发。重发的事件除 `seq` 外各字段不变。

> **2026-12-26 说明**：重发的时刻按摄像头的实现写明（分工文档 3.3 节同日加了说明，
> 用户确认保持现状）。`score` 和 `loudness` 的取值范围仍然不约定（见上文）；摄像头
> 现在的量程是 0 到 100。

## 3. 设备端接入（摄像头项目）

SDK 公开 API：`IotcOhDevReportCharState(const IotcCharState state[], uint32_t num)`
（`interfaces/kits/oh_connect/iotc_oh_device.h`）。`IotcCharState{svcId, data, len}`
的 `data` 是序列化后的第 2 节 JSON 事件对象文本。

注册服务与两个只读特征（进程生命周期内字符串需保持有效，静态区）：

```c
static const IotcServiceInfo g_svcInfo[] = {
    {"cust.voice", "cust.voice"},   /* svcType, svcId */
};
/* IotcOhSetOption(IOTC_OH_OPTION_DEVICE_SVC_INFO, g_svcInfo, 1); */
```

特征 `mic`/`speaker` 经 Get 回调应答（设备有没有麦克风、扬声器）：

```json
{"mic":true,"speaker":true}
```

上报（唤醒词检测触发处调用；一次唤醒调一次，重发由调用方按上面的节奏补发）：

```c
static int32_t ReportWake(double score, double loudness)
{
    char wakeId[25] = {0};
    /* 每次唤醒生成唯一实例标识（示例：随机 24 hex；单调计数同样合规），
       同一次唤醒的重发沿用同一个值 */
    FillUniqueHex(wakeId, sizeof(wakeId));
    char data[160] = {0};
    (void)snprintf(data, sizeof(data),
        "{\"eventType\":\"cust.wake\",\"wakeId\":\"%s\",\"score\":%g,\"loudness\":%g,"
        "\"timestamp\":%lld}",
        wakeId, score, loudness, (long long)GetEpochMs());
    IotcCharState state[1] = {{0}};
    state[0].svcId = "cust.voice";
    state[0].data = data;
    state[0].len = (uint32_t)strlen(data);
    return IotcOhDevReportCharState(state, 1);
}
```

上报去向由 SDK 决定：仅发给**会话活跃**（已配对）的控制端（与「有人经过」事件
相同，见 `person-passed-event.md` 第 3 节的设备侧前提：订阅后先发一条
指令再等上报）。

## 4. 控制端接收（控制中枢项目）

```cpp
session->SubscribeEvent(observer);   // 与「有人经过」共用订阅与监听
/* EventObserver::OnEvent(udid, eventName, data)：在 data 的 services 数组中找
 * sid == "cust.voice" 的元素，其 data.eventType == "cust.wake" 即唤醒上报，
 * 取 wakeId/score/loudness/timestamp。 */
```

控制中枢一侧的选定过程（分工文档 3.3 节「控制中枢一侧的过程」第 1、2 步）：

1. 收到唤醒上报后等待 **200 毫秒**，收齐这一轮的上报。
2. 选定一台设备：**正在对话的设备优先**；否则选分数最高的。分数差距小于 5 算
   「不能直接比较」（3.3 节「分数不能直接比较时参考音量」的解释，2026-12-23 与
   用户确认），差距按这一轮里最高的分数算起；这样的上报里选音量最高的。音量也
   相等时选先上报的（解释性的决定：3.3 节没有说并列时怎么办）。
3. 同一次唤醒的重发只算一次：按 (设备, wakeId) 记住最近 2 秒内见过的上报，期间
   同 (设备, wakeId) 的事件不参加仲裁、也不开新一轮（解释性的决定：重发的三份最晚在
   1.4 秒发出，2 秒的窗口覆盖最后一份；3.3 节只说重发「只算一次」）。选定之后、被控制中枢连上之前，
   设备的重发到达时同样被去掉。

选定之后控制中枢向选定的设备请求音频上行；
连上本身就是对设备的确认，没被连上的设备按第 2 节的节奏重发、最多 3 份后放弃。

## 5. 参考实现与测试基准

- 虚拟摄像头（本组件 `device/linux/virtual_camera/`）：`cust.voice` 服务与 `cust.wake` 事件的
  参考实现，stdin 行协议触发（`wake [分数 [音量]]`，缺省 80、30；分数与音量用于
  控制中枢侧选定规则的联调）。
- 控制端电脑版测试：`tests/pc/device_report_test.cpp` 断言线格式的解析；唤醒仲裁在控制中枢的应用里，
  它的电脑版测试断言第 4 节的选定过程。
- 两侧联调冒烟：配对建会话后虚拟摄像头 `wake 90 40` 触发 → 控制端在约 200 毫秒后
  选定它并记日志。
