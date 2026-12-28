# DSL 执行引擎（含场景库）· 实现设计

| | |
|---|---|
| 状态 | 已实现，并通过验收。2026-12-26 按通过验收的实现回写，改动见文末“回写记录”；回写前的状态是“设计稿，待评审” |
| 日期 | 2026-12-24 |
| 概要设计 | `docs/01-家庭智能中枢概要设计.md` 3.5 节 |
| 公共基础 | `docs/implementation/02-公共基础-实现设计.md` |
| 参考 | 思源笔记《场景描述协议 v1.0》 |

---

## 1. 模块结构

```
dsl/
├── schema.ts        场景 DSL 和规则信号的结构
├── compiler.ts      入库前的静态检查
├── library.ts       场景库：入库、版本管理、回滚，保存规则信号的定义
├── scheduler.ts     按预定的时刻触发场景
├── executor.ts      执行器
└── dsl-module.ts    模块入口
```

---

## 2. 场景 DSL

场景 DSL 是一个 YAML 文件。文本不超过 64 KB，步骤不超过 100 个，超过的按格式错误处理（`bad_yaml`、`bad_step`）。

### 2.1 字段

| 字段 | 必填 | 取值 | 说明 |
|---|---|---|---|
| `id` | 是 | `rule.<区域>.<名>` | 场景的唯一标识。区域和名由小写字母、数字、下划线组成 |
| `version` | 否 | 递增的正整数 | 版本号，由场景库在入库时填写。每保存一次加 1，旧版本保留 |
| `name` | 是 | 字符串 | 名称 |
| `urgency` | 否，缺省 `convenience` | `safety`、`comfort`、`convenience` | 紧急程度 |
| `notify` | 否，缺省 `passive` | `none`、`passive`、`push`、`voice` | 执行完成后的告知方式 |
| `trigger` | 是 | 见 2.2 | 触发方式 |
| `gate` | 否，缺省为空 | 信号谓词的列表 | 执行前必须全部满足 |
| `steps` | 是 | 见 2.3 | 执行步骤，按顺序执行 |

文件中出现的设备、设备组、功能点、信号和分段，都必须是已经登记的条目。

### 2.2 触发方式

三种触发方式可以只写一种，也可以同时写多种。

| 触发方式 | 写法 | 含义 | 由谁发起执行 |
|---|---|---|---|
| 用户指令 | `intents: ["开始做饭"]` | 用户说出其中一句话时执行 | Agent 判断用户的话与某一句相符后，发起执行 |
| 预定时刻 | `schedule: ["07:30"]` | 每天到达这些时刻时执行 | DSL 执行引擎的定时器发起执行 |
| 分段 | `segment: kitchen_cooking`，另可写 `phase: enter` 或 `phase: exit`，缺省为 `enter` | 进入或退出这个分段时执行 | 主动服务引擎匹配到场景后，发起执行 |

分段是家中的一种状态，例如“厨房正在做饭”。分段由规则信号定义（见 2.5），主动服务引擎据此判断当前是否处于这个分段。进入是指从不处于变为处于，退出是指从处于变为不处于。

### 2.3 执行步骤

步骤按顺序执行，有三种。

| 步骤 | 写法 | 说明 |
|---|---|---|
| 动作 | `target` 和 `set`，可以带 `when`、`on_fail` | 对一个目标设置功能点 |
| 并行组 | `parallel`，可以带 `when`、`on_fail` | 组内的各个动作同时开始 |
| 延时 | `delay: 3m` | 等待一段时间，最长 5 分钟 |

| 项 | 写法 | 说明 |
|---|---|---|
| `target` | `device.<设备标识>` 或 `group.<组标识>` | 目标是一台设备或一个设备组。设备组的标识本身以 `group.` 开头时（默认的模拟设备组是 `group.kitchen_lights`），可以写成 `group.group.kitchen_lights`；也可以把开头的 `group.` 当作目标的前缀，写成 `group.kitchen_lights`。查找设备组时先按去掉前缀后的名字找，找不到再加上 `group.` 前缀找，所以两种写法都能找到这个设备组 |
| `set` | `{ switch: true, speed: 2 }` | 功能点名和要设置的值 |
| `when` | 一个信号谓词 | 执行到这一步时判断一次，不满足时跳过这一步 |
| `on_fail` | `continue`（缺省）或 `abort` | `continue`：记下失败的设备，继续执行后面的步骤。`abort`：不再执行后面的步骤 |

信号谓词有两种写法：

- 只写信号名，如 `pm25.high`。信号的值为 `true` 时满足。
- `信号名 比较符 值`，如 `room.kitchen.presence == false`。比较符有 `==`、`!=`、`>`、`>=`、`<`、`<=`。

### 2.4 示例

```yaml
id: rule.kitchen.cooking_enter
version: 4
name: 烹饪模式-进入
urgency: comfort
notify: passive
trigger:
  segment: kitchen_cooking        # phase 缺省为 enter
gate: []                          # 执行前必须全部满足的信号谓词
steps:
  - parallel:
      - target: group.kitchen_lights
        set: { brightness: 80 }
      - target: device.hood
        set: { switch: true, speed: 2 }
  - when: pm25.high
    target: device.fresh_air
    set: { switch: true }
```

### 2.5 规则信号

规则信号是由其他信号按规则计算得到的信号。分段就是一种规则信号。规则信号的定义保存在场景库中，由主动服务引擎计算。

```yaml
key: kitchen_cooking               # 信号名
name: 厨房正在做饭
all:                               # 全部满足时，这个信号的值为 true
  - room.kitchen.presence == 有人
  - device.hood.switch == true
hold: 2m                           # 条件需要保持的时长，缺省为 0
```

规则信号的定义也是入库前检查的对象。已经被场景引用的规则信号不能删除。

规则信号定义的格式检查返回下面的错误码：

| 情况 | 错误码 |
|---|---|
| 缺少 `key`，或 `key` 含有小写字母、数字、下划线和点之外的字符 | `bad_rule` |
| 信号名占用了其他种类信号的写法：以 `device.`、`room.`、`member.` 开头，等于 `home.mode` 或 `home.vulnerable` | `bad_rule` |
| 缺少 `name` | `bad_rule` |
| `all` 不是非空的谓词列表 | `bad_rule` |
| `hold` 的格式不对 | `bad_rule` |
| `all` 中某个条件的写法不是信号谓词 | `bad_predicate` |
| `all` 引用了没有定义的信号，或者引用了它自己 | `unknown_signal` |

### 2.6 信号

场景 DSL 中引用的信号来自主动服务引擎的情境表，信号的种类见《主动服务引擎 · 实现设计》2.1 节。

---

## 3. 注册表

场景 DSL 中能写什么，由下面几张注册表决定。

| 注册表 | 内容 | 所在模块 |
|---|---|---|
| 成员注册表 | 成员、角色、身份识别方式 | 公共基础 |
| 设备与组注册表 | 设备、设备组、所在房间 | 端侧设备管理模块的设备信息 |
| 功能点注册表 | 每个可设置项的类型、取值范围、是否可逆、侵入方式、是否涉及摄像或麦克风 | 端侧设备管理模块的设备信息 |
| 信号 | 情境表中的全部信号和规则信号的定义 | 主动服务引擎、DSL 执行引擎 |
| 评分常量 | 统一仲裁模块使用的各项常数 | 公共基础的配置 |

---

## 4. 静态检查

场景入库前完成下面的检查。前三项检查不通过时，场景不入库，并返回全部错误。后两项只产生标记或告警，不阻止入库。

| 检查 | 内容 | 错误码 |
|---|---|---|
| 格式检查 | 文件能解析为 YAML，并且不超过 64 KB；必填字段齐全；`id` 的格式正确；`urgency` 和 `notify` 的取值合法；`trigger` 至少写了一种触发方式，`intents`、`schedule`、`segment`、`phase` 的写法正确；`steps` 不为空，不超过 100 步，每一步都是 2.3 节规定的三种之一，延时不超过 5 分钟；`gate` 和 `when` 中每一项都是信号谓词 | `bad_yaml`、`bad_id`、`bad_name`、`bad_value`、`bad_trigger`、`bad_step`、`bad_predicate` |
| 引用校验 | `target` 中的设备或设备组已登记；`set` 中的功能点存在，值在取值范围内；`gate`、`when` 和规则信号定义中引用的信号或规则信号已定义；`trigger.segment` 引用的规则信号已定义 | `unknown_device`、`unknown_group`、`unknown_point`、`bad_value`、`unknown_signal` |
| 蕴含剔除 | `gate` 中与触发所用规则信号的定义条件相同的谓词，自动剔除，并返回告警。只在进入分段时剔除（`phase` 为 `enter`，也是缺省值）；退出分段时这些条件不成立，不能当作已满足，所以不剔除。被剔除后，保存到场景库的场景文本中也不再有这些条件，执行时读到的就是剔除后的前置条件 | 告警 `implied_gate` |
| 冲突集提取 | 列出场景设置的每一对“设备 × 功能点”。与已生效场景比较，两者有重叠时返回告警 | 告警 `conflict_overlap` |
| 可逆性聚合 | 任一步骤设置了不可逆的功能点时，场景标记为“确认后执行” | 标记 `confirmRequired` |

设备组按组内的每台设备展开。冲突集也按展开后的设备计算。

---

## 5. 场景库

### 5.1 存储

```
<数据目录>/dsl/scenes/<场景标识>/v<版本号>.yaml    该版本的完整场景 DSL
<数据目录>/dsl/index.json                         场景索引
<数据目录>/dsl/rules.yaml                         规则信号的定义
```

```typescript
interface SceneIndex {
  scenes: Record<string, {             // 键为场景标识
    name: string;
    status: 'draft' | 'active' | 'retired';
    current: number;                   // 当前生效的版本号，没有生效版本时为 0
    versions: number[];                // 已有的全部版本号
    confirmRequired: boolean;          // 是否为“确认后执行”的场景
    conflictSet: string[];             // 占用的“设备标识.功能点名”
    updatedAt: number;
  }>;
}
```

### 5.2 接口

| 接口 | 说明 |
|---|---|
| `submit(dslText, actor, activate)` | 解析并检查场景，通过后保存一个新版本。`actor` 是提交方，取 `agent` 或 `evolution`。`activate` 为 `true` 时，这个版本成为当前生效版本 |
| `submitRule(ruleText)` | 保存一个规则信号的定义 |
| `activate(id)` | 让草稿状态的场景生效 |
| `retire(id)` | 场景下线：状态改为 `retired`，`current` 改为 0 |
| `rollback(id)` | 把上一个版本的内容保存为新版本，并设为当前版本 |
| `get(id, version?)` | 返回场景 DSL。不带 `version` 时返回当前生效版本 |
| `list()` | 返回场景索引 |
| `getRule(key)`、`listRules()` | 读取规则信号的定义 |
| `resolve(scene)` | 把设备组展开，列出场景设置的每一对“设备 × 功能点”，供统一仲裁模块使用 |
| `expandCommands(scene)` | 把 `resolve` 的结果按设备归并，得到仲裁请求的 `commands`：每台设备和它设置的功能点名，不带设置值。执行场景时，执行器从场景 DSL 中读取设置值 |

### 5.3 版本规则

| 规则 | 内容 |
|---|---|
| 版本号 | 第一次保存为 1，之后每次保存加 1，只增不减 |
| 状态 | 新场景的初始状态为 `draft`。`activate` 之后为 `active`，`retire` 之后为 `retired` |
| 生效 | 只有 `active` 状态场景的 `current` 版本会被执行，它的分段触发才会登记到主动服务引擎 |
| 登记 | 生效版本变化时（保存并生效、`activate`、`rollback`），向主动服务引擎重新登记触发方式；`retire` 时注销 |
| 回滚 | 回滚生成一个新版本，内容与上一个版本相同，不删除任何已有版本。只有一个版本时返回 `{ ok: false, code: 'no_previous' }` |

登记给主动服务引擎的内容：

```typescript
interface TriggerRegistration {
  sceneId: string;
  version: number;
  urgency: Urgency;
  segment: string;                      // 触发所用的规则信号
  phase: 'enter' | 'exit';
  cooldownMs: number;                   // 两次触发之间的最小间隔，取配置项 sceneCooldownMs
}
```

---

## 6. 执行器

### 6.1 输入与输出

执行指令由统一仲裁模块在放行时生成。仲裁请求带有 `sceneId` 时，生成执行场景的指令；没有 `sceneId`，并且请求的 `commands` 只有一项、带有 `set` 时，生成设置单个设备的指令，`set` 取自这一项。

```typescript
type Directive =
  | {                                  // 执行一个场景
      kind: 'scene';
      directiveId: string;
      sceneId: string;
      version: number;                 // 0 表示当前生效版本
      notifyOverride?: NotifyLevel;    // 仲裁要求改变告知方式时给出
      requestId: string;               // 仲裁请求的编号，回执按它对应
      source: 'agent' | 'schedule' | 'proactive';
      memberId?: MemberId;             // 发起这次执行的成员，执行记录带上它
    }
  | {                                  // 执行单个设备的设置
      kind: 'device';
      directiveId: string;
      deviceId: DeviceId;
      set: Record<string, PropertyValue>;   // 取自仲裁请求中这一项 command 的 set
      requestId: string;
      source: 'agent' | 'schedule' | 'proactive';
      memberId?: MemberId;             // 发起这次执行的成员，执行记录带上它
    };

interface ExecutionReceipt {
  directiveId: string;
  requestId: string;
  status: 'succeeded' | 'partial' | 'failed';
  reason?: 'scene_not_found' | 'scene_inactive' | 'gate_failed' | 'device_failed' | 'aborted' | 'timeout' | 'cancelled';
  failures: { deviceId: DeviceId; point: string; code: ControlCode | 'not_effective' }[];
  startedAt: number;
  finishedAt: number;
}
```

| 接口 | 说明 |
|---|---|
| `execute(directive)` | 开始执行，不等待执行完成。执行结束后通过回执通知 |
| `onReceipt(callback)` | 订阅执行回执，每条执行指令结束时调用一次。返回取消订阅的函数 |

### 6.2 执行过程

```mermaid
stateDiagram-v2
    [*] --> 读取场景
    读取场景 --> 前置检查: 场景存在且已生效
    读取场景 --> 结束: 场景不存在或未生效
    前置检查 --> 执行步骤: 谓词全部满足
    前置检查 --> 结束: 有谓词不满足
    执行步骤 --> 执行步骤: 执行下一步
    执行步骤 --> 结束: 全部步骤执行完，或超过总时长
    结束 --> [*]
```

```
execute(directive):
  同一场景已有一个实例正在执行      → 终止旧实例，旧实例的回执原因为 cancelled
  directive.kind 为 scene:
    读取场景。不存在或未生效        → 状态 failed，原因 scene_not_found 或 scene_inactive
    逐条判断 gate 中的谓词，读的是情境表。有谓词不满足 → 状态 failed，原因 gate_failed
    按 steps 的顺序逐个执行步骤
  directive.kind 为 device:
    执行一个动作，目标是这台设备，设置的是 set 中的各项
  发出 ExecutionReceipt，写入一条 execution 日志
```

| 步骤类型 | 执行方式 |
|---|---|
| 动作 | 按 6.3 节执行 |
| 并行组 | 组内的动作同时开始，每个动作按 6.3 节执行 |
| 延时 | 等待 `delay` 指定的时间 |

带有 `when` 的步骤，执行到它时判断谓词，不满足时跳过。

整个执行过程超过 10 分钟时停止，回执的原因为 `timeout`。

状态判定：没有任何失败时为 `succeeded`；有失败的设备，并且至少有一台设备成功时为 `partial`，原因 `device_failed`；有失败的设备，但一台设备都没有成功时为 `failed`，原因 `device_failed`；没有执行到任何设备就结束时（例如所有的步骤都被 `when` 跳过，或者设备组中没有设备）为 `failed`，不带原因。

执行结束写入的 `execution` 日志带有请求编号、来源、场景或设备、涉及的房间、状态、原因、没有成功的设备和耗时，并带上发起这次执行的成员标识。

### 6.3 动作的执行

```
runAction(target, set):
  目标是设备组时，展开为组内的全部设备
  对每台设备并行调用 device.control({ deviceId, set })
  返回 ok 为 false 的设备：记入 failures，code 为返回值
  等待 commandSettleMs
  对下发成功的每台设备回读:
    set 中的每个功能点，用 device.getState 读取实际值
    全部一致                  → 该设备成功
    否则对该设备单独再下发一次，再等待 commandSettleMs，再回读一次
    第二次回读仍不一致        → 记入 failures，code 为 not_effective
  有失败且 on_fail 为 abort   → 不再执行后面的步骤，回执的原因为 aborted
```

一致性判断：布尔值和字符串完全相等；数值的差的绝对值不大于取值范围（`max − min`）的 2%，没有取值范围时完全相等。

`device.control` 的调用设有 3 秒超时，超时按 `adapter_error` 处理。

### 6.4 告知

场景的全部步骤执行完后，按下表处理告知。告知方式取执行指令中的 `notifyOverride`，没有时取场景的 `notify`。

| 告知方式 | 处理 |
|---|---|
| `none`、`passive` | 不发送通知 |
| `push` | 调用 `sendNotification`，渠道为 `app` |
| `voice` | 调用 `sendNotification`，渠道为 `tts` |

通知的文字为“场景「名称」已执行”。

只有执行结果为 `succeeded` 或 `partial` 时才发出这条通知。执行失败、被取消，或者没有执行到任何设备时，不发“已执行”的通知。

---

## 7. 预定时刻的触发

`scheduler.ts` 每分钟检查一次：当前本地时刻与某个生效场景的 `schedule` 中某一时刻相同时，向统一仲裁模块提交这个场景的请求，来源为 `schedule`。

---

## 8. 错误处理

| 情况 | 处理 |
|---|---|
| 静态检查不通过 | 不入库，返回全部错误的错误码和对应的字段 |
| 提交时目标设备不存在 | 静态检查返回 `unknown_device`，不入库 |
| 场景生效后设备被注销，或离线 | 执行时 `control` 返回 `offline`，该设备记入 `failures`，其他设备照常执行 |
| 补发后仍未生效 | 记入 `failures`，code 为 `not_effective` |
| 通知发送失败 | 不影响执行回执，由通知模块写入 `notify_failed` 日志 |
| 执行超过 10 分钟 | 停止执行，回执的原因为 `timeout` |
| 同一场景被再次触发 | 旧实例终止，回执原因为 `cancelled`；新实例从头执行 |
| `index.json` 或 `rules.yaml` 读取失败 | 把原文件改名为以 `.bak` 结尾的文件，按空文件处理。各版本文件仍在，可以重新提交恢复 |
| 执行过程中进程退出 | 没有回执。统一仲裁模块中该请求占用的资源到期后自动释放 |

---

## 9. 验收标准

### 9.1 功能

| 编号 | 验证内容 | 断言 |
|---|---|---|
| F1 | 格式检查与引用校验 | 第 4 节的每一个错误码各构造一个样例，均返回对应的错误码，且不入库 |
| F2 | 蕴含剔除 | `gate` 中与规则信号定义条件相同的谓词被剔除，并返回 `implied_gate` |
| F3 | 冲突集 | 场景的 `conflictSet` 按设备组展开后计算；与已生效场景有重叠时返回 `conflict_overlap` |
| F4 | 确认后执行 | 任一步骤设置了不可逆的功能点时，索引中的 `confirmRequired` 为 `true` |
| F5 | 版本管理 | 同一场景保存三次，版本号依次为 1、2、3；`get` 默认返回当前生效版本 |
| F6 | 生效与下线 | 草稿状态的场景不能执行，也没有登记触发方式；`activate` 后两者都生效；`retire` 后触发方式被注销 |
| F7 | 回滚 | `rollback` 后生成新版本，内容与上一个版本相同；只有一个版本时返回 `no_previous` |
| F8 | 前置检查 | `gate` 中有谓词不满足时不执行任何步骤，回执原因为 `gate_failed` |
| F9 | 回读与补发 | 第一次回读不一致的设备被补发一次；补发后一致则不计入 `failures`，仍不一致则计入，code 为 `not_effective` |
| F10 | `when` 与 `on_fail` | `when` 不满足的步骤被跳过；`on_fail` 为 `abort` 且有设备失败时，后面的步骤不再执行 |
| F11 | 再次触发 | 同一场景正在执行时被再次触发，旧实例的回执原因为 `cancelled`，新实例执行完成 |
| F12 | 告知 | `notify` 为 `none`、`passive` 时不发通知；`push`、`voice` 分别经 `app`、`tts` 渠道发送；`notifyOverride` 优先于场景的 `notify` |
| F13 | 预定时刻 | 到达 `schedule` 中的时刻时，向统一仲裁模块提交一次来源为 `schedule` 的请求 |
| F14 | 单个设备的设置 | `kind` 为 `device` 的执行指令按 6.3 节执行，回执格式与场景执行相同 |

---

## 回写记录（2026-12-26）

2026-12-26 按通过验收的实现回写本文。依据的代码是 hub-core 分支 `task/OPHE-11-mcp-session-idle` 的提交 `4c6802a`。

| 位置 | 改动 | 依据 |
|---|---|---|
| 2 | 补充场景 DSL 的大小上限（64 KB）和步骤数量的上限（100 步） | `hub-core/src/dsl/schema.ts:10` |
| 2.3 | 说明设备组标识的两种写法都能查到设备组 | `hub-core/src/device/device-module.ts:164` |
| 2.5 | 补充规则信号定义的格式检查和错误码 `bad_rule`、`bad_predicate` | `hub-core/src/dsl/schema.ts:290`、`hub-core/src/dsl/compiler.ts:213` |
| 4 | 格式检查增加 `bad_predicate`，`urgency`、`notify` 取值不合法时返回 `bad_value`；蕴含剔除只在进入分段时进行，保存的场景文本随之改变 | `hub-core/src/dsl/schema.ts:114`、`hub-core/src/dsl/compiler.ts:167`、`hub-core/src/dsl/library.ts:63` |
| 5.2 | 增加 `expandCommands`；执行场景的仲裁请求不带 `set` | `hub-core/src/dsl/library.ts:402`、`hub-core/src/gate/types.ts:12` |
| 6.1、6.2、6.4 | 执行指令带上成员标识；`kind` 为 `device` 的指令来自仲裁请求中的 `set`；补充状态判定的细则和执行日志的内容；只有执行成功或部分成功时才发“已执行”的通知 | `hub-core/src/gate/gate-module.ts:141`、`hub-core/src/dsl/executor.ts:160`、`hub-core/src/dsl/executor.ts:340` |
| 9.2 | 补充开发板上的实测值 | OPHE-8 验收的交付评论，测试计划 5.4 节 |

### 9.2 性能

| 编号 | 项目 | 指标 |
|---|---|---|
| P1 | 收到执行指令到开始执行第一步（不含等待设备生效） | 20 毫秒以内 |
| P2 | 静态检查一个包含 20 个步骤的场景 | 10 毫秒以内 |

上表是电脑上的指标。开发板的处理器比电脑慢，开发板上这一版以 2026-12-26 的实测值为指标：收到执行指令到开始执行第一步 5.7 至 6.8 毫秒，在指标之内；静态检查一个包含 20 个步骤的场景 26 至 30 毫秒，没有达到 10 毫秒，已经确认接受实测值。静态检查发生在保存场景的时候，不在设备事件的处理路径上。完整的对照见测试计划 5.4 节。
