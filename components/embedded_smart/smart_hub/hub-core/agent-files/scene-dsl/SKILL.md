---
name: scene-dsl
description: 家庭智能中枢的场景 DSL 的写法。需要为中枢起草或修改一个场景（一条自动化，例如“门打开后开灯”“书房有人在读书时把台灯调亮”）时使用。说明场景 DSL 的字段、触发方式、执行步骤、信号谓词，以及规则信号（分段）的定义方法。
---

# 场景 DSL

场景用一段 YAML 描述，由 `saveScene` 工具提交。中枢在入库前做静态检查，检查不通过时不会保存，并返回每一处错误的代码和字段。

## 何时使用

- 用户希望某件事以后自动发生（“以后门一开就开灯”）：先执行一次，再起草一个场景。
- `listScenes` 中没有能覆盖用户需求的场景。
- 修改已有的场景：保持 `id` 不变，提交新的内容，版本号会自动加 1。

## 场景的字段

```yaml
id: rule.<区域>.<名>        # 必填。区域和名只用小写字母、数字、下划线，例如 rule.living.movie_on
name: 场景的名称             # 必填
urgency: convenience        # 可选：safety、comfort、convenience（缺省）
notify: passive             # 可选：none、passive（缺省）、push、voice
trigger:                    # 必填，三种触发方式至少写一种
  intents: ["开始做饭"]      #   用户说出其中一句话时执行
  schedule: ["07:30"]        #   每天到达这些时刻时执行
  segment: kitchen_cooking   #   进入（或退出）这个分段时执行；另可写 phase: enter（缺省）或 exit
gate: []                     # 可选：执行前必须全部满足的信号谓词
steps: []                    # 必填：按顺序执行的步骤
```

- `urgency`：涉及燃气、烟雾、跌倒、安防的场景取 `safety`；改善舒适度的取 `comfort`；其余取 `convenience`。紧急程度越高，越容易在有人在休息时被放行。
- `notify`：`voice` 语音播报，`push` 手机提示，`passive` 只体现在设备状态上，`none` 不告知。

## 执行步骤

步骤按顺序执行，有三种：

```yaml
steps:
  - target: device.light.study        # 动作：对一台设备设置功能点
    set: { switch: true, brightness: 80 }
  - parallel:                         # 并行组：组内的动作同时开始
      - target: group.kitchen_lights
        set: { brightness: 80 }
      - target: device.hood.kitchen
        set: { switch: true, speed: 2 }
    on_fail: continue                 # 可选：continue（缺省）记下失败的设备继续执行；abort 不再执行后面的步骤
  - delay: 2m                         # 延时：最长 5 分钟
  - when: room.study.illuminance < 100     # 可选：执行到这一步时判断一次，不满足时跳过这一步
    target: device.light.study
    set: { switch: true }
```

- `target` 写 `device.<设备标识>` 或 `group.<组标识>`。设备标识、组标识、功能点名和取值范围都从 `listDevices`、`listGroups` 的返回内容中取，不要自己编造。
- `set` 里的值必须符合功能点的类型和取值范围。
- 不要写 `version`，版本号由中枢填写。

## 信号谓词

`gate` 和 `when` 中写信号谓词，有两种写法：

- 只写信号名：`pm25.high`，信号的值为 `true` 时满足。
- `信号名 比较符 值`：比较符有 `==`、`!=`、`>`、`>=`、`<`、`<=`，例如 `room.kitchen.presence == 有人`、`room.study.illuminance < 100`、`device.hood.kitchen.switch == true`。

常用的信号：

| 信号 | 含义 | 取值 |
|---|---|---|
| `room.<房间>.presence` | 房间里有没有人 | `有人`、`无人` |
| `room.<房间>.illuminance` 等带 signal 的属性 | 房间的环境 | 属性的值 |
| `room.<房间>.activity` | 房间里的人在做什么 | 读书、观影、办公、就餐、睡眠、其他 |
| `device.<设备标识>.<属性名>` | 设备的属性 | 属性的值 |
| `device.<设备标识>.<事件名>` | 设备上报的事件（例如烟感报警） | `true` |
| `home.mode` | 时段 | 晨、日、晚、夜 |
| `home.vulnerable` | 家中有婴儿或需要照护的病人 | `true`、`false` |
| 规则信号的名字 | 见下一节 | `true`、`false` |

可以用 `getSituation` 查看当前有哪些信号及其取值。

## 规则信号（分段）

分段是家中的一种状态，例如“厨房正在做饭”，由规则信号定义，写法如下，用 `saveRule` 工具提交：

```yaml
key: kitchen_cooking          # 信号名：小写字母、数字、下划线
name: 厨房正在做饭
all:                          # 全部满足时，这个信号的值为 true
  - room.kitchen.presence == 有人
  - device.hood.kitchen.switch == true
hold: 2m                      # 可选：条件需要保持的时长，缺省为 0
```

场景用 `trigger.segment` 引用规则信号。一个规则信号可以引用另一个规则信号；被引用的规则信号要先提交。

## 示例

门打开后打开玄关灯，只依赖设备信号，不需要规则信号：

```yaml
id: rule.hallway.light_on
name: 门开灯亮
trigger:
  segment: hallway_door_open
steps:
  - target: device.light.hallway
    set: { switch: true }
```

配合的规则信号：

```yaml
key: hallway_door_open
name: 玄关门开着
all:
  - device.door.hallway.open == true
```

书房有人在读书、照度偏低时，把台灯调亮：

```yaml
id: rule.study.reading_light
name: 阅读灯光
urgency: comfort
trigger:
  segment: study_reading
steps:
  - target: device.light.study
    set: { switch: true, brightness: 80 }
```

```yaml
key: study_reading
name: 书房有人在读书
all:
  - room.study.presence == 有人
  - room.study.activity == 读书
  - room.study.illuminance < 100
hold: 2m
```

## 常见的错误

| 错误码 | 原因 |
|---|---|
| `bad_yaml` | 文本不是合法的 YAML |
| `bad_id` | `id` 没有写成 `rule.<区域>.<名>`，或者含有大写字母、`..`、斜杠 |
| `bad_name` | 缺少 `name` |
| `bad_trigger` | 没有写触发方式，或者写法不对 |
| `bad_step` | 步骤不是动作、并行组、延时之一；延时超过 5 分钟 |
| `unknown_device`、`unknown_group` | 设备或设备组没有登记 |
| `unknown_point` | 设备没有这个功能点 |
| `bad_value` | 设置的值超出取值范围，或者 `urgency`、`notify` 的取值不对 |
| `unknown_signal` | 引用的信号或规则信号不存在 |

提交后工具还会返回两类告警，它们不影响入库：`implied_gate` 表示前置条件与分段的定义条件重复，已经自动剔除；`conflict_overlap` 表示与另一个已生效场景设置了相同的功能点。
