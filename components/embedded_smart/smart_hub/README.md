# 家庭智能中枢（smart_hub）

家庭智能中枢运行在家庭内的主控设备上。它向下接入并控制 OpenHarmony 生态设备，向家庭成员提供两类服务：响应指令（理解家庭成员的话，操作设备或回答问题）和主动服务（在合适的时机自动调整设备，不需要用户先下指令）。模型运行在外挂算力上，由中枢按需调用；设备状态、日志等数据保存在家庭本地，不依赖云端。

这个目录是家庭智能中枢的代码，包含设计文档、中枢服务、设备上的应用、构建脚本和测试模拟器五部分。

## 目录

| 目录 | 内容 | 详细说明 |
|---|---|---|
| `docs/` | 概要设计和各模块的实现设计 | 本文的“设计文档”一节 |
| `hub-core/` | 中枢服务 | 本文的“hub-core”一节 |
| `hub-app/` | 应用：在设备上运行中枢服务和 Agent | `hub-app/README.md` |
| `hub-build/` | 生成 Agent 的运行时 | `hub-build/README.md` |
| `simulator/` | 网页版测试模拟器：模拟设备状态、事件和信号，查看房间效果 | `simulator/README.md` |

设备接入（发现、配对、连接 OneConnect 设备）由与这个目录同级的 `oneconnect/` 组件提供，说明见 `../oneconnect/README.md`。

## 各部分怎样配合

- **hub-core（中枢服务）**：包含端侧设备管理、DSL 执行引擎、统一仲裁、主动服务引擎、Agent 接入、持续进化六个模块。它保存设备的状态，执行场景，并决定每一次操作是否可以执行。
- **Agent**：上游的 OpenDesk，代码不作修改。它理解用户的自然语言请求，需要查询或操作设备时，通过 MCP 调用 hub-core 提供的工具。
- **hub-app（应用）**：在设备上运行 hub-core 和 Agent，启动时看护这两个进程，并在两者之间以及对外提供本地接口。Agent 的运行时（Node.js、glibc、OpenDesk 及其依赖）放在应用的安装包里。
- **hub-build**：生成 Agent 的运行时，并把 hub-core 的构建产物一起打进 hub-app 的安装包。
- **simulator（测试模拟器）**：在电脑上用浏览器打开，通过 hub-core 的 `/sim` 接口模拟设备状态变化、设备事件和信号，并实时查看各房间的设备状态。
- **OneConnect（设备接入）**：与这个目录同级的组件。应用通过它发现、配对并连接 OneConnect 设备（目前是摄像头），状态页显示这些设备的状态。hub-core 中的 OneConnect 适配器从应用取得这些设备和它们的在线状态，并收到设备上报的事件（有人经过、唤醒上报），所以 Agent 能列出这些设备，场景也能用到这些事件。这些设备目前没有可以设置的功能，所以还不能控制它们。

用户说的一句话连同身份信息提交到 hub-core 的本地接口，由它转给 Agent。Agent 调用工具时，一次设备操作先经过统一仲裁的检查，再由 DSL 执行引擎完成。主动服务不经过 Agent 和模型：主动服务引擎根据设备和环境的状态判断是否执行某个场景。

## 从源码到设备

需要 Node.js 22.19 或更高、Python 3.8 或更高，以及带 OpenHarmony SDK 的 DevEco Studio。

1. 生成运行时，其中会构建 hub-core。在 `hub-build` 目录下运行 `python tools/build_runtime.py`。
2. 生成 OneConnect 协议核心的库，构建应用时要用到它。第一次先在 `../oneconnect` 目录下运行 `bash tools/fetch-third-party.sh`
   取来第三方源码，再运行 `bash tools/build-core-arm64.sh ../smart_hub/hub-app/entry/libs/arm64-v8a`；协议核心的源码有
   改动后，重新运行后一个命令。
3. 构建应用并安装到设备。在 `hub-app` 目录下运行 `tools/build.sh`。
4. 启动应用并与 Agent 对话：
   ```
   hdc shell aa start -b com.aihome.hub -a EntryAbility
   hdc fport tcp:8766 tcp:8766
   python tools/chat.py --health
   ```

每一步的细节和可选的参数见 `hub-build/README.md`、`hub-app/README.md` 和 `../oneconnect/README.md`。

## hub-core

### 目录结构

```
hub-core/
├─ src/                  源码（TypeScript）
│  ├─ main.ts            组装各个模块并启动
│  ├─ cli.ts             命令行入口
│  ├─ http.ts            本地接口
│  └─ agent/ common/ device/ dsl/ evolution/ gate/ proactive/ sim/    各模块
├─ agent-files/          给 Agent 用的文件：角色说明和场景 DSL 的写法
├─ defaults/             默认的成员和模拟设备
├─ tools/                调试工具
├─ tests/                unit/（单元测试）、integration/（集成测试）、e2e/（端到端测试）
└─ build.mjs             构建脚本
```

### 构建、测试和检查

在 `hub-core` 目录下运行：

| 命令 | 作用 |
|---|---|
| `npm ci` | 安装依赖 |
| `npm run build` | 构建，生成 `dist/hub.js`，以及它运行时需要的 `dist/agent-files/` 和 `dist/defaults/` |
| `npm test` | 单元测试 |
| `npm run test:integration` | 集成测试 |
| `npm run check` | 类型检查 |
| `npm run test:e2e` | 端到端测试。它需要真实的 OpenDesk 和模型服务，所以默认跳过；设置 `HUB_E2E_*` 环境变量后才会运行，各变量的含义见 `tests/e2e/real-agent.test.ts` 的开头 |

### 在电脑上运行

构建之后，在 `hub-core` 目录下运行 `node dist/hub.js`。它只监听 `127.0.0.1:8767`，数据保存在当前目录的 `hub-data/` 下，按 Ctrl+C 结束。

默认配置下，hub-core 把用户的话转给 hub-app 的本地接口（`127.0.0.1:8766`）。电脑上没有运行 hub-app 时，可以在另一个终端运行 `node tools/gateway-stub.mjs` 代替它：不带动 OpenDesk 的地址时它固定回复，带上 `--opendesk <地址>` 时它把请求转给真实的 OpenDesk。

### 启动参数

| 参数 | 作用 |
|---|---|
| `--data-dir <目录>` | 保存数据的目录，默认是当前目录下的 `hub-data/` |
| `--port <端口>` | 本地接口的端口，默认 8767 |
| `--opendesk-config-dir <目录>` | OpenDesk 的配置目录。给出后，hub-core 启动时在其中的 `setting.json` 里登记自己提供的 MCP 服务，并把场景 DSL 的写法说明放到这个目录 |
| `--agent-workdir <目录>` | Agent 的工作目录。给出后，hub-core 启动时把角色说明（`agent-files/AGENTS.md`）放到这里 |

### 本地接口

hub-core 只监听 `127.0.0.1`，请求体最大 64 KB：

| 接口 | 作用 |
|---|---|
| `GET /health` | 返回 `ok` 和版本号 |
| `POST /message` | 请求体 `{"text": "要说的话", "identity": {...}}`。hub-core 把话转给 Agent，等 Agent 回答后返回 `{"ok": true, "reply": "..."}`；没能完成时同样返回 HTTP 200，`ok` 为 `false`，原因写在 `error` 中 |
| `POST /cancel` | 取消正在处理的那一轮对话 |
| `/mcp` | MCP 协议的入口，Agent 通过它调用工具 |
| `/sim/*` | 测试模拟器接口：读取设备状态、信号和最近事件，写入模拟的设备状态、设备事件和信号。见 `simulator/README.md` |

### 配置

hub-core 读取数据目录下的 `config.json`。没有写的项使用默认值。主要的配置项：

| 配置项 | 含义 | 默认值 |
|---|---|---|
| `agent.url`、`agent.timeoutMs` | hub-app 的本地接口，以及等待 Agent 回答的时间 | `http://127.0.0.1:8766/message`，270000 毫秒 |
| `oneconnect.url` | hub-app 的本地接口，hub-core 通过它取得 OneConnect 接入的设备。留空时不接入这些设备 | `http://127.0.0.1:8766` |
| `vlm.url` | 行为识别服务的地址 | 空 |
| `voice.url` | 本地语音合成服务的地址 | 空 |
| `push.url` | 手机 App 接收提示的服务地址 | 空 |
| `evolution.time` | 持续进化模块每天运行的时刻 | `03:00` |
| `offlineTimeoutMs` | 设备超过这个时长没有消息，视为离线 | 60000 毫秒 |
| `admitThreshold` | 统一仲裁的放行阈值 | 1 |

全部配置项见 `src/common/config.ts`。

### 调试工具

`tools/` 下的工具都在 `hub-core` 目录下用 Node.js 运行：

| 工具 | 作用 |
|---|---|
| `chat.mjs "要说的话"` | 向本地接口的 `/message` 发送一句话，打印回复；`--health` 查询是否就绪，`--cancel` 取消当前这一轮对话 |
| `gateway-stub.mjs` | 代替 hub-app 的本地接口，见“在电脑上运行” |
| `hello-mcp.mjs` | 只提供一个 hello 工具的 MCP 服务，用来核对 Agent 是否连接并调用了工具 |
| `perf.mjs` | 测量各性能指标，结果可以用 `--out` 保存成文件 |

## 设计文档

| 文档 | 内容 |
|---|---|
| `docs/01-家庭智能中枢概要设计.md` | 概要设计：系统定位、整体结构和各模块的职责 |
| `docs/implementation/02-公共基础-实现设计.md` | 公共基础：配置、日志、本地接口、存储等 |
| `docs/implementation/03-端侧设备管理模块-实现设计.md` | 端侧设备管理模块 |
| `docs/implementation/04-主动服务引擎-实现设计.md` | 主动服务引擎 |
| `docs/implementation/05-Agent接入-实现设计.md` | Agent 接入 |
| `docs/implementation/06-统一仲裁模块-实现设计.md` | 统一仲裁模块 |
| `docs/implementation/07-DSL执行引擎-实现设计.md` | DSL 执行引擎 |
| `docs/implementation/08-持续进化模块-实现设计.md` | 持续进化模块 |
| `docs/home-hub-architecture.drawio` | 总体架构图：交互入口、三个程序（hub-app、Agent、hub-core）、中枢服务内的各模块、设备与模型之间的数据流，依据上面的设计文档绘制 |
