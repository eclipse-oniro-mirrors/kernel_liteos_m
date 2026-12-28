# Agent 接入 · 实现设计

| | |
|---|---|
| 状态 | 已实现，并通过验收。2026-12-26 按通过验收的实现回写，改动见文末“回写记录”；回写前的状态是“设计稿，待评审” |
| 日期 | 2026-12-24 |
| 概要设计 | `docs/01-家庭智能中枢概要设计.md` 3.3 节 |
| 公共基础 | `docs/implementation/02-公共基础-实现设计.md` |

---

## 1. 模块结构

```
agent/
├── mcp-server.ts       MCP 服务：登记工具，接收 Agent 发来的工具调用，管理 MCP 会话（见第 4 节）
├── tools.ts            各工具的名称、参数和处理
├── conversation.ts     对话入口：识别成员，给对话请求排队，记录当前对话的成员
├── agent-client.ts     调用 Agent：把一句话交给 hub-app 的本地接口，等待回复
├── agent-config.ts     启动时在 OpenDesk 的配置中登记 MCP 服务器，放置技能文件和角色说明
├── intents.ts          把设备控制操作转换成仲裁请求，并把仲裁回执转换成文字
├── scene-author.ts     场景和规则信号的起草、提交、生效和下线
├── feedback.ts         显式反馈的记录
└── agent-module.ts     模块入口
```

Agent 由上游的 OpenDesk 提供，运行在独立的程序里。本模块是中枢服务与 Agent 之间全部的联系，做三件事：

| 事项 | 方向 | 做法 |
|---|---|---|
| 提供工具 | Agent 到中枢服务 | 运行一个 MCP 服务。Agent 通过 MCP 调用工具，本模块再转给相应的模块处理 |
| 提交对话 | 中枢服务到 Agent | 通过 hub-app 的本地接口，把一句话交给 Agent 处理，等待回复 |
| 登记 | 启动时 | 在 OpenDesk 的配置中登记上面的 MCP 服务，并把技能文件和角色说明放到 Agent 一侧 |

---

## 2. 启动时放到 Agent 一侧的内容

下面三项在每次启动时执行，都要在 Agent 启动之前完成。

**登记 MCP 服务器**。在 OpenDesk 配置目录的 `setting.json` 中，找到 `applications.mcpmgr.servers` 这一项，它是一个列表。确保列表中有下面这一项：

```json
{
  "id": "smarthub",
  "name": "smarthub",
  "transport": "streamableHttp",
  "url": "http://127.0.0.1:8767/mcp",
  "enabled": true
}
```

`url` 中的端口取启动参数 `--port` 的值。

| 情况 | 处理 |
|---|---|
| 没有 `id` 为 `smarthub` 的项 | 加入这一项 |
| 有这一项，但 `url` 或 `enabled` 与上面不同 | 改成上面的内容 |
| 有这一项，且内容相同 | 不改动文件 |
| `setting.json` 不存在 | 新建文件，只写入这一项 |

OpenDesk 启动时会校验整个 `setting.json`，有一项不合法就放弃整个文件。所以写这个文件时遵守下面的规则：

| 规则 | 内容 |
|---|---|
| 只改自己的一项 | 文件中的其他内容原样保留 |
| 先备份 | 把原文件复制为 `setting.json.bak` |
| 一次写入 | 先写到临时文件，再改名覆盖原文件 |
| 写后检查 | 重新读取文件，确认能解析，并且原有的其他内容都还在。不满足时用备份恢复原文件，写错误日志 |

**技能文件**。把 `agent-files/scene-dsl/SKILL.md` 复制到 OpenDesk 配置目录下的 `apps/skills/resources/scene-dsl/SKILL.md`。目标文件不存在，或内容与本项目中的文件不同，就写入。Agent 启动时读取这个文件，起草场景时按其中约定的格式输出场景 DSL。

**角色说明**。把 `agent-files/AGENTS.md` 复制到 Agent 的工作目录下，同样是在文件不存在或内容不同的时候写入。角色说明中与本项目有关的约定主要有：

| 约定 | 内容 |
|---|---|
| 确认方式 | 需要用户确认或补充信息时，直接在回复中说明，并结束这一轮对话。不使用向用户提问的工具 |
| 设备操作 | 查询和控制设备、执行和保存场景，都通过本模块提供的工具完成。不读写文件，不执行命令 |
| 成员标识 | 工具的参数里没有成员标识，成员由中枢服务识别 |
| 需要用户处理 | 工具返回 `needsUser` 为 `true` 时，向用户说明原因，得到同意后带上 `confirmed` 重新调用同一个工具 |
| 执行已有场景 | 用户的话与某个场景的触发语句意思相同时，调用 `runScene`，不逐台设置设备 |
| 起草场景的时机 | 用户希望以后自动处理，而没有合适的场景时，先用 `controlDevice` 执行一次，再起草场景并调用 `saveScene`。时机见第 6 节和第 7 节 |
| 草稿、解释和反馈 | 有草稿状态的场景时，在下一次对话中向用户说明；用户问中枢为什么做了某个动作时，用 `getRecentActions` 和 `getSituation` 查询后回答；用户做出评价时调用 `recordFeedback` |

角色说明中没有规定用哪一种语言回答。Agent 对中文提问经常用英文回答：2026-12-26 验收时，记录了回答文字的 20 轮中文提问中，15 轮用英文回答，4 轮用中文回答，1 轮中英文夹杂。已经确认保持现状，不修改角色说明，不要求 Agent 用中文回答。

---

## 3. 对话入口

交互入口设备把用户的话转成文字后，提交到中枢服务的 `POST /message`。

```typescript
interface MessageRequest {              // 入口设备提交的内容
  text: string;                         // 用户的话
  identity: Identity;                   // 入口设备给出的身份信息
}

interface MessageResponse {             // 返回给入口设备的内容
  ok: boolean;
  reply?: string;                       // Agent 的回复
  error?: string;                       // ok 为 false 时的原因
}
```

```mermaid
sequenceDiagram
    autonumber
    participant D as 入口设备
    participant C as 对话入口
    participant H as hub-app
    participant A as Agent
    participant T as 工具
    participant G as 统一仲裁模块
    participant E as DSL 执行引擎

    D->>C: 提交文字和身份信息
    C->>C: 识别成员，记下当前对话的成员
    C->>H: 提交文字
    H->>A: 处理这句话
    A->>T: 调用工具 controlDevice
    T->>G: 仲裁请求，带当前对话的成员标识
    G->>E: 执行指令
    G-->>T: 仲裁回执
    E-->>T: 执行回执
    T-->>A: 工具结果
    A-->>H: 回复文字
    H-->>C: 回复文字
    C->>C: 清除当前对话的成员
    C-->>D: 回复文字
```

处理过程：

```
handleMessage(request):
  memberId = identifyMember(request.identity)
  request.identity.room 有值       → proactive.setMemberRoom(memberId, room)
  把 { text, memberId, 发起方: 用户 } 加入对话队列
  轮到它时，调用 agent.request(text, memberId)，等待结果（见第 11 节）
  写入一条 conversation 日志
  成功   → 返回 { ok: true, reply }
  失败   → 返回 { ok: false, error }
```

**当前对话**。模块保存一份当前对话的记录：

```typescript
interface CurrentConversation {
  seq: number;                  // 对话的序号，每轮加 1
  memberId?: MemberId;          // 发起这轮对话的成员。由模块发起的请求没有成员
  startedAt: number;
}
```

`agent.request` 提交一句话之前写入这条记录，Agent 回复、出错或超时之后清除。工具执行时从中读取成员标识：

| 情况 | 工具调用使用的成员标识 |
|---|---|
| 有一轮对话正在进行 | 这轮对话的 `memberId`，没有成员时为空 |
| 没有进行中的对话 | `guest` |

工具的参数里没有成员标识，模型无法指定。

**排队**。对话请求按提交的先后顺序处理，同一时间只进行一轮。用户发起的对话和模块发起的请求（见第 11 节）共用同一个队列。

**取消**。`POST /cancel` 取消正在处理的那一轮对话：调用 hub-app 的 `/cancel`，清除当前对话，向这轮对话的调用方返回“已取消”。排队中的请求不受影响。

被取消的那一轮，hub-app 之后可能返回 HTTP 200 和已经生成的一部分文字（见第 11 节）。这由中枢服务自己取消，它不读取这个响应，以取消的结果为准，入口设备得到的是“已取消”。

---

## 4. 工具一览

| 工具 | 参数 | 处理 |
|---|---|---|
| `listDevices` | `room?`、`type?` | 返回每台设备的元信息、可读取的属性和可设置的功能点 |
| `listGroups` | 无 | 返回设备组 |
| `getDeviceState` | `deviceIds: string[]` | 返回各设备的当前状态 |
| `getSituation` | `keys?: string[]` | 返回情境表中的信号 |
| `controlDevice` | `deviceId`、`set`、`confirmed?` | 设置一台设备的功能点，见第 5 节 |
| `runScene` | `sceneId`、`confirmed?` | 发起执行一个场景，见第 5 节 |
| `getActionResult` | `requestId` | 返回一次设备控制或场景执行的最终结果，见 5.3 节 |
| `listScenes` | 无 | 返回场景的标识、名称、状态、触发方式、紧急程度和告知方式 |
| `getScene` | `sceneId` | 返回场景 DSL 的文本 |
| `saveScene` | `dsl`、`confirmed` | 提交场景 DSL，见第 7 节 |
| `saveRule` | `rule` | 提交一个规则信号的定义 |
| `activateScene` | `sceneId` | 让草稿状态的场景生效 |
| `retireScene` | `sceneId` | 下线一个场景，或放弃一个草稿 |
| `getRecentActions` | `room?`、`limit?` | 返回最近 24 小时中枢执行过的动作，见第 8 节 |
| `notify` | `text`、`channel` | 发出通知，见第 9 节 |
| `recordFeedback` | `text`、`sentiment`、`room?` | 记录显式反馈，见第 10 节 |

工具通过 MCP 服务提供给 Agent，遵守下面的约定：

| 项 | 约定 |
|---|---|
| 名称 | MCP 服务返回的工具名不带前缀，就是上表中的名称，只用字母、数字和下划线。OpenDesk 在名称前面加上第 2 节中登记的服务器名，得到 `smarthub__<工具名>`；它呈现给模型、并在对话事件中使用的名称还带有 OpenDesk 的 MCP 管理器的前缀，是 `mcpmgr-smarthub__<工具名>`。角色说明中写的是工具的名称以 `smarthub__` 开头 |
| 参数 | 每个工具的参数用 JSON Schema 描述，并且不接受未定义的参数。OpenDesk 可能在参数中附带一个 `description` 字段，收到时忽略 |
| 结果 | 结果是一段 JSON 文本。处理成功时 `ok` 为 `true`；出错时 `ok` 为 `false`，并带有 `code` 和 `message` |
| 并发 | Agent 可能同时调用多个工具，每个工具的处理都要允许并发执行 |
| 篇幅 | 全部工具的说明保持简短，合计不超过 16,000 个字符。超过时，Agent 要先查询工具列表才能调用 |

**请求体的大小**。`/mcp` 请求体的大小上限是 1 MB，本地接口的其他请求是 64 KB。`saveScene` 的参数里是一整段场景 DSL，64 KB 不够。超过上限的请求返回 HTTP 413。

**MCP 会话**。`/mcp` 是有会话的 MCP 端点，会话按下面的方式管理：

| 时机 | 处理 |
|---|---|
| 客户端发来初始化请求（`initialize`） | 建立一个会话，在响应中给出会话编号 |
| 会话建立之后 | 一直保留。不设空闲时限，不因为空闲而关闭 |
| 客户端发来 `DELETE /mcp`，并带有会话编号 | 结束这个会话 |
| 中枢服务停止 | 关闭全部会话 |
| 不带会话编号的请求，或者会话编号对应的会话已经不存在的请求 | `POST` 交给一个新建的、没有登记的会话处理：初始化请求照常建立会话；其他请求被拒绝（HTTP 400），不留下会话。`GET` 和 `DELETE` 被拒绝：不带会话编号时返回 400，带了会话编号而会话不存在时返回 404 |

**会话不按空闲时间回收，这是有意的，与 MCP 规范的建议不同。** 规范建议服务端让长期空闲的会话过期，对过期的会话编号返回 404，由客户端重新初始化。这里不这样做，原因是：

1. Agent（OpenDesk）只在启动时初始化一次会话，之后一直用同一个会话编号调用工具，不会重新初始化。只要服务端设置了空闲时限，用户离开足够久（过夜、外出几天）之后，Agent 的工具调用就会全部失败，返回 HTTP 400 和 `Server not initialized`，直到中枢服务和 Agent 都重新启动。家里的中枢大部分时间处于空闲，这种情况会经常出现。
2. 保留回收、等同一个会话编号的请求再次到来时让它在服务端重新可用，这种做法在 SDK 1.32.3 中没有干净的实现方式：有会话的传输对象只接受自己在处理初始化请求时生成的会话编号，SDK 没有公开的接口可以恢复一个会话。
3. 不回收的代价很小。工具的处理不保存会话状态，一个会话在服务端只有一个服务端对象和一个传输对象，占用堆内存约 26 至 30 KB。会话只在客户端发来初始化请求时建立，正常情况下只有 OpenDesk 启动时建立的那一个。

会话积累的情况：只有 Agent 重新启动（例如它意外退出）而中枢服务没有重新启动时，原来的会话保留到中枢服务下一次重新启动，每次多占约 30 KB。hub-app 在中枢服务退出时会同时重启 Agent，所以正常使用中会话不会积累。

如果只有中枢服务重新启动，而 Agent 没有重新启动，Agent 仍使用旧的会话编号，调用会失败，直到 Agent 重新启动。这与按空闲回收时相同；hub-app 在中枢服务退出时会同时重启 Agent，正常使用中不会出现这种情况。

更换 Agent 或者升级 SDK 时，要留意这里的会话管理方式：新的 Agent 如果会在会话失效后重新初始化，就可以改回按规范建议的做法。

`controlDevice`、`runScene`、`getActionResult` 和 `saveScene` 的参数定义如下。

```json
// controlDevice
{
  "type": "object",
  "properties": {
    "deviceId": { "type": "string", "description": "设备标识" },
    "set": {
      "type": "object",
      "description": "要设置的功能点和值",
      "additionalProperties": { "type": ["boolean", "number", "string"] }
    },
    "confirmed": { "type": "boolean", "description": "用户已确认执行", "default": false }
  },
  "required": ["deviceId", "set"],
  "additionalProperties": false
}

// runScene
{
  "type": "object",
  "properties": {
    "sceneId": { "type": "string", "description": "场景标识" },
    "confirmed": { "type": "boolean", "description": "用户已确认执行", "default": false }
  },
  "required": ["sceneId"],
  "additionalProperties": false
}

// getActionResult
{
  "type": "object",
  "properties": {
    "requestId": { "type": "string", "description": "执行结果尚未返回时，工具给出的请求编号" }
  },
  "required": ["requestId"],
  "additionalProperties": false
}

// saveScene
{
  "type": "object",
  "properties": {
    "dsl": { "type": "string", "description": "场景 DSL 的 YAML 文本，写法见 scene-dsl 技能" },
    "confirmed": { "type": "boolean", "description": "用户已同意记住这个场景", "default": false }
  },
  "required": ["dsl"],
  "additionalProperties": false
}
```

---

## 5. 设备控制动作

### 5.1 生成仲裁请求

| 工具 | 请求内容 |
|---|---|
| `controlDevice` | `source` 为 `agent`，`memberId` 为当前对话的成员（见第 3 节），`urgency` 为 `convenience`，`commands` 为这台设备和 `set` 中的功能点，`notify` 为 `none`。`irreversible` 为这些功能点中有一个不可逆，`touchesPrivacy` 为有一个涉及摄像或麦克风 |
| `runScene` | `source` 为 `agent`，`memberId` 为当前对话的成员（见第 3 节），`urgency`、`notify` 取自场景，`sceneId` 和 `version` 取自场景，`commands` 为场景库的 `resolve` 的结果，`irreversible` 取自场景索引的 `confirmRequired`，`touchesPrivacy` 为场景设置的功能点中有一个涉及摄像或麦克风 |

两个请求的 `confirmed` 都取自工具参数。

### 5.2 处理仲裁回执

| 仲裁回执 | 处理 | 返回给 Agent 的内容 |
|---|---|---|
| `admit` | 等待执行结果，最多 `actionWaitMs`，见 5.3 节 | 执行结果的文字说明 |
| `downgrade` | 等待执行结果，最多 `actionWaitMs`，见 5.3 节 | 执行结果的文字说明，并注明告知方式已降低 |
| `confirm_required`，原因为 `irreversible` | 不执行 | 这个动作不可逆，需要 OWNER 或 ADMIN 确认 |
| `confirm_required`，原因为 `low_score` | 不执行 | 这个动作可能打扰到人，需要用户确认 |
| `reject`，原因为 `not_permitted` | 不执行 | 确认的成员没有权限，需要 OWNER 或 ADMIN 确认 |
| `reject`，原因 `conflict_tie` | 不执行 | 与另一个请求冲突，需要用户决定 |
| `reject`，原因 `conflict_lower` | 不执行 | 另一个优先级更高的请求正在执行 |
| `reject`，原因为 `irreversible` 或 `unknown_command` | 不执行 | 不能执行的原因 |

需要用户处理的情况，Agent 向用户说明后，带上 `confirmed` 为 `true` 重新调用工具。

### 5.3 等待执行结果

仲裁放行后，工具等待这次请求的执行回执，最多等待 `actionWaitMs`。

| 情况 | 返回给 Agent 的内容 |
|---|---|
| 在 `actionWaitMs` 内收到执行回执 | 执行回执的文字说明 |
| 超过 `actionWaitMs` 仍未收到 | “已开始执行，结果尚未返回”，并带上这次请求的编号 `requestId` |

Agent 需要最终结果时，调用 `getActionResult`：

| `requestId` 对应的执行 | 返回给 Agent 的内容 |
|---|---|
| 已结束 | 执行回执的文字说明 |
| 仍在执行 | “仍在执行” |
| 查不到这个请求，或记录已超过 24 小时 | “没有找到这次执行” |

执行结果在收到回执后保存 24 小时，供查询。中枢服务重启后，之前的结果查不到。

**执行回执的文字说明**

| 执行回执 | 文字说明 |
|---|---|
| `succeeded` | 已执行 |
| `partial` | 已执行，以下设备没有成功：设备名、功能点、原因 |
| `failed`，原因 `gate_failed` | 前置条件不满足，没有执行 |
| `failed`，其他原因 | 没有执行，并给出原因 |

---

## 6. 由用户指令触发的场景

场景的触发方式中带有 `intents` 时，Agent 把用户的话与这些 `intents` 比较。意思相同的，调用 `runScene` 执行这个场景，不再逐台设置设备。意思不同，或没有任何场景的 `intents` 相符时，用 `controlDevice` 设置设备（见第 5 节）。

**起草场景的时机**。统一为“用户希望以后自动处理时才起草”，也就是下面两种情况之一：

- 用户提出的需求没有场景可以覆盖，并且用户明确说了“记住”“以后都这样”；
- 用户要求把这次的需求做成场景。

这时 Agent 先用 `controlDevice` 执行一次，再起草场景并调用 `saveScene`（见第 7 节）。用户没有这样表示时，Agent 只执行一次，或者询问要不要做成场景，不主动保存草稿。这样约定是因为：每一次没有对应场景的需求都起草并保存草稿，会多出一个草稿和一次询问，草稿在用户决定之前还会在之后的对话中被提起。

这一条是 2026-12-26 确认的决定。在此之前，概要设计和本文第 7 节的时序图写的是“没有对应的场景就先执行一次，再起草场景保存为草稿”，角色说明和本文第 6 节、第 7 节的表格写的是上面统一的写法，验收以角色说明为准。

---

## 7. 场景的起草与保存

```mermaid
sequenceDiagram
    autonumber
    participant U as 家庭成员
    participant A as Agent
    participant S as 场景起草
    participant L as 场景库

    U->>A: 提出需求，没有对应的场景，并且希望以后自动处理
    A->>A: 先执行一次（controlDevice，见第 5 节）
    A->>A: 起草场景 DSL
    A->>S: saveScene(dsl)，confirmed 为 false
    S->>L: submit(dsl, agent, false)
    alt 静态检查不通过
        L-->>S: 错误列表
        S-->>A: 错误码和对应的字段
        A->>A: 修改后重新提交
    else 静态检查通过
        L-->>S: 版本号
        S-->>A: 已保存为草稿
        A->>U: 说明场景的内容，询问是否记住
        U-->>A: 同意
        A->>S: activateScene(sceneId)
        S->>L: activate(sceneId)
        L-->>S: 已生效
        S-->>A: 已生效
    end
```

| 情况 | Agent 的处理 |
|---|---|
| 用户提出的需求没有场景可以覆盖，并且用户希望以后自动处理，也就是明确说了“记住”“以后都这样”，或者要求做成场景 | 先用 `controlDevice` 执行一次，再起草场景 DSL 并调用 `saveScene` |
| 用户提出的需求没有场景可以覆盖，但没有要求记住，也没有要求做成场景 | 只用 `controlDevice` 执行一次，或者询问要不要做成场景。不主动保存草稿 |
| 用户明确表示“记住”“以后都这样” | 调用 `saveScene` 时 `confirmed` 为 `true`，场景保存后直接生效 |
| 其他情况 | 调用 `saveScene` 时 `confirmed` 为 `false`，场景保存为草稿。Agent 向用户说明场景的内容，用户同意后调用 `activateScene`，不同意时调用 `retireScene` 放弃这个草稿 |
| 用户要求修改已有场景 | 修改场景 DSL 后调用 `saveScene`，场景标识不变，生成新的版本 |
| 场景由分段触发，而它引用的规则信号还不存在 | 先用 `saveRule` 提交规则信号的定义，再提交场景 |
| 存在草稿状态的场景 | Agent 在与用户的下一次对话中说明这些场景，请用户决定是否生效 |

起草场景时，Agent 按第 2 节放置的技能文件中约定的格式编写场景 DSL，并按下面的规则取值：

| 内容 | 取值来源 |
|---|---|
| 前置条件和规则信号中引用的信号 | `getSituation` 返回的信号 |
| 目标设备、设备组、功能点和取值范围 | `listDevices` 和 `listGroups` 的返回内容 |
| 紧急程度 | 涉及燃气、烟雾、跌倒、安防的场景取 `safety`，其余按需求取 `comfort` 或 `convenience` |

---

## 8. 解释中枢的动作

`getRecentActions` 读取最近 24 小时内类型为 `proposal`、`gate_receipt`、`execution` 的日志记录，按时间倒序返回，最多 `limit` 条，默认 20 条。给出 `room` 时，只返回触发依据中带有该房间信号的记录。Agent 用这些记录回答“刚才灯为什么自己亮了”这类问题。

---

## 9. 通知

`notify` 直接调用 `sendNotification`，不经过统一仲裁模块。返回 `{ ok }`，`ok` 为 `false` 表示通知没有发出。

---

## 10. 显式反馈

用户对中枢执行过的动作做出评价时，Agent 调用 `recordFeedback`。

| 参数 | 取值 |
|---|---|
| `text` | 用户的原话 |
| `sentiment` | `positive` 或 `negative` |
| `room?` | 评价针对的房间，能确定时填写 |

工具调用主动服务引擎的 `recordExplicitFeedback`，成员标识取当前对话的成员（见第 3 节）。主动服务引擎写入 `feedback_explicit` 日志，记录中带有这个成员标识。

---

## 11. 调用 Agent

其他模块需要 Agent 做一件事时，通过 `agent.request` 提交一段话。

```typescript
agent.request(text: string, memberId?: MemberId): Promise<{
  ok: boolean;
  reply?: string;                      // Agent 的回复
  code?: 'not_ready' | 'busy' | 'timeout' | 'failed';   // 失败的原因
}>
```

```
request(text, memberId):
  在对话队列中等待，直到前面的对话结束
  写入当前对话记录，memberId 取参数的值
  向 agent.url 发送 POST，请求体为 { text }，超时为 agent.timeoutMs
    返回 { ok: true, reply }             → 结果为 { ok: true, reply }
    HTTP 409，Agent 正在处理上一条消息    → 2 秒后重试
    HTTP 503，Agent 还没有就绪            → 2 秒后重试
    超过 agent.timeoutMs 还没有收到回复   → 调用 hub-app 的 /cancel，结果为 timeout
    其他失败                             → 结果为 failed
  重试的累计等待时间达到 agent.timeoutMs 时不再重试：409 的结果为 busy，503 的结果为 not_ready
  清除当前对话记录，写入一条 conversation 日志
  返回结果
```

| `code` | 含义 |
|---|---|
| `not_ready` | 直到等待时间用完，Agent 都没有就绪 |
| `busy` | 直到等待时间用完，Agent 都在处理别的对话 |
| `timeout` | 这一轮对话超过了 `agent.timeoutMs`，已取消 |
| `failed` | 连接 hub-app 失败，或 hub-app 返回了其他错误 |

`agent.request` 等待期间，Agent 调用的工具使用这轮对话的 `memberId`。

**一轮对话被中止时，hub-app 可能返回 HTTP 200 和已经生成的文字。** `/cancel` 发出之后，hub-app 返回的结果有三种：HTTP 502；HTTP 200 和一句占位的文字“（Agent 没有返回文字内容）”；HTTP 200 和 Agent 已经生成的一部分文字。第三种情况下 `ok` 为 `true`，只看响应看不出这一轮被中止过。中枢服务自己取消这一轮时，不采用随后收到的响应，结果取“已取消”；等待超时的时候，它先调用 `/cancel`，结果取 `timeout`。所以经中枢服务提交的对话不受影响，入口设备得到明确的原因“已取消”。

直接调用 hub-app 的 8766 接口的程序要知道这一点。流式对话中，调用方先收到状态为 `aborted` 的事件，之后是 `idle` 和 `done`；`done` 事件的 `ok` 仍是 `true`，`reply` 是已经生成的那一部分。非流式对话只能从内容判断。

**hub-app 网关自己的超时（已知的情况）。** hub-app 的网关等待上游（OpenDesk）的读超时是 300 秒。超过之后，网关向调用方报错：非流式对话返回 HTTP 502，流式对话返回一个 `ok` 为 `false` 的 `done` 事件。网关不向上游发出中止请求，OpenDesk 在后台继续处理这一轮；此后再调用 `/cancel`，网关也不会向上游发出中止请求。

中枢服务自己的超时 `agent.timeoutMs` 是 270 秒，比网关早 30 秒。超时后中枢服务先调用 `/cancel` 中止这一轮，再返回 `timeout`，所以经中枢服务提交的对话不会遇到这种情况。它只影响直接调用 8766 的程序，在模型长时间不回应时出现“网关已经报错，Agent 还在后台运行”。网关是 hub-app 原有的部分，本版不修改。

---

## 12. 错误处理

| 情况 | 处理 |
|---|---|
| 工具参数不符合定义 | 返回校验错误信息，Agent 修正参数后重新调用 |
| 场景标识不存在 | `runScene`、`getScene`、`activateScene`、`retireScene` 返回“场景不存在” |
| 场景是草稿状态 | `runScene` 返回“场景尚未生效” |
| 入口没有给出身份信息 | 按 `guest` 处理 |
| 没有进行中的对话时收到工具调用 | 按 `guest` 处理 |
| 调用统一仲裁模块时发生异常 | 返回“暂时无法执行” |
| `getActionResult` 查不到请求 | 返回“没有找到这次执行” |
| Agent 没有就绪 | 对话请求每 2 秒重试一次，累计等待 `agent.timeoutMs` 后，向入口设备返回“Agent 没有就绪” |
| Agent 正在处理其他调用方的对话 | 同上，超时后向入口设备返回“Agent 正忙，请稍后再试” |
| 一轮对话超过 `agent.timeoutMs` | 取消这一轮，向入口设备返回“处理超时” |
| 写入 `setting.json` 失败，或写后检查不通过 | 用备份恢复原文件，写错误日志，继续启动。下一次启动时重新登记 |
| 技能文件或角色说明写入失败 | 写错误日志，继续启动。下一次启动时重新写入 |

---

## 13. 验收标准

### 13.1 功能

| 编号 | 验证内容 | 断言 |
|---|---|---|
| F1 | 登记 MCP 服务器 | 首次启动后，`setting.json` 的 `applications.mcpmgr.servers` 中有 `id` 为 `smarthub` 的一项，文件的其他内容与启动前相同；再次启动时不改动文件 |
| F2 | 技能文件和角色说明 | 启动后，OpenDesk 配置目录下有 `apps/skills/resources/scene-dsl/SKILL.md`，Agent 的工作目录下有 `AGENTS.md`，内容与本项目中的文件相同 |
| F3 | 查询工具 | `listDevices`、`listGroups`、`getDeviceState`、`getSituation`、`listScenes`、`getScene` 返回的内容与各模块的接口一致 |
| F4 | 成员标识 | 工具的参数中没有成员标识；一轮对话期间调用的工具，请求中的 `memberId` 等于这轮对话的成员；没有进行中的对话时，`memberId` 为 `guest` |
| F5 | 成员位置 | 入口带有房间时，主动服务引擎中写入了该成员的位置 |
| F6 | 对话排队 | 两轮对话先后到达时，前一轮结束后才开始后一轮；前一轮结束后，入口设备收到它的回复 |
| F7 | 单个设备的设置 | `controlDevice` 生成 5.1 节规定的仲裁请求；执行在 `actionWaitMs` 内结束时，返回执行回执的文字说明 |
| F8 | 执行结果晚于等待时间 | 执行超过 `actionWaitMs` 时，工具返回“已开始执行”和请求编号；之后用这个编号调用 `getActionResult`，能取到执行回执 |
| F9 | 需要确认 | 回执为 `confirm_required` 或原因为 `conflict_tie` 时，工具不执行，返回需要用户处理的原因；带 `confirmed` 重新调用后放行 |
| F10 | 用户指令触发场景 | 用户的话与某个场景的 `intents` 相符时，Agent 调用 `runScene` |
| F11 | 保存草稿 | `confirmed` 为 `false` 时场景为草稿状态，不登记触发方式，不能执行 |
| F12 | 生效与放弃 | `activateScene` 后场景生效并登记触发方式；`retireScene` 后触发方式被注销 |
| F13 | 修改场景 | 用同一个场景标识再次 `saveScene`，版本号加 1 |
| F14 | 规则信号 | `saveRule` 提交的定义保存后，可以被场景引用 |
| F15 | 通知 | `notify` 不经过统一仲裁模块，直接调用 `sendNotification` |
| F16 | 显式反馈 | `recordFeedback` 使主动服务引擎写入一条带有成员标识的 `feedback_explicit` 日志 |
| F17 | 解释 | `getRecentActions` 只返回最近 24 小时的记录；给出 `room` 时只返回该房间的记录 |
| F18 | 调用 Agent | hub-app 返回 409、503 时，`agent.request` 每 2 秒重试一次，等待时间用完后分别返回 `busy`、`not_ready`；超过 `agent.timeoutMs` 时调用 `/cancel` 并返回 `timeout` |
| F19 | 取消 | 调用 `/cancel` 后，正在处理的那一轮对话被取消，它的调用方收到“已取消”，排队中的请求继续处理 |
| F20 | MCP 会话 | 会话在客户端初始化时建立，不因为空闲而关闭：空闲 31 分钟之后，用同一个会话编号调用工具仍然成功。不带会话编号的非初始化请求被拒绝，不留下会话。客户端用 DELETE 结束会话之后，这个会话不再被持有，其他会话不受影响 |

---

## 回写记录（2026-12-26）

2026-12-26 按通过验收的实现回写本文。依据的代码是 hub-core 分支 `task/OPHE-11-mcp-session-idle` 的提交 `4c6802a`，以及 hub-app 的 `05812d0`。

| 位置 | 改动 | 依据 |
|---|---|---|
| 2 | 角色说明的约定按实际的 `AGENTS.md` 补充；写明角色说明没有规定回答的语言，Agent 经常用英文回答，已确认保持现状 | `hub-core/agent-files/AGENTS.md`，OPHE-8 验收的交付评论 |
| 3 | 补充被取消的那一轮在 hub-app 一侧可能返回 200 和部分文字，中枢服务不采用这个响应 | `hub-app/entry/src/main/ets/agent/AgentGateway.ets:937`、`hub-core/src/agent/agent-client.ts:59` |
| 4 | 工具的名称：MCP 服务返回的名称不带前缀，OpenDesk 呈现给模型的是 `mcpmgr-smarthub__<工具名>` | `opendesk/src/main/applications/mcpmgr/mcp-lazy-tools.ts:173`，开发板上的对话记录 |
| 4 | `/mcp` 请求体的大小上限是 1 MB | `hub-core/src/agent/mcp-server.ts:18` |
| 4 | 新增“MCP 会话”：会话在初始化时建立，一直保留到客户端用 DELETE 结束它或者服务停止，不按空闲回收；写明原因，以及这与 MCP 规范的建议不同 | `hub-core/src/agent/mcp-server.ts:1`、`hub-core/src/agent/mcp-server.ts:158` |
| 6、7 | 起草场景的时机统一为“用户希望以后自动处理时才起草”，时序图和表格相应修改 | `hub-core/agent-files/AGENTS.md:12`，2026-12-26 确认的决定 |
| 11 | 写明被中止的那一轮可能返回 200 和已经生成的文字；写明 hub-app 网关 300 秒的超时不中止上游，只影响直接调用 8766 的程序 | `hub-app/entry/src/main/ets/agent/AgentGateway.ets:44`、`hub-core/src/common/config.ts:44` |
| 13 | 增加 F20（MCP 会话），对应测试计划的 TC-AGT-22 至 TC-AGT-24 | `hub-core/tests/unit/agent.test.ts:617` |
