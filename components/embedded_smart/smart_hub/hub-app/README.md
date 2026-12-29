# 家庭智能中枢应用（hub-app）

在 OpenHarmony 设备上运行中枢服务（hub-core）和 Agent（上游 OpenDesk）的应用，并向中枢内的其他模块提供本地接口。应用声明为设备的桌面，做法与 TVAgent 相同。

## 本地接口

接口只监听 `127.0.0.1:8766`：

| 接口 | 作用 |
|---|---|
| `GET /health` | 返回 `ok`、`state`（`installing` / `starting` / `ready` / `failed`）和 `busy` |
| `POST /message` | 请求体 `{"text": "..."}`，等 Agent 回答完毕后返回 `{"ok": true, "reply": "..."}`；Agent 未就绪返回 503，正忙返回 409 |
| `POST /message`（流式） | 请求体 `{"text": "...", "stream": true}`，边执行边推送过程，见下一节 |
| `POST /cancel` | 中止当前这次回答 |
| `POST /permission` | 请求体 `{"id": "...", "reply": "once" | "always" | "reject"}`，回答 Agent 的一条许可请求 |
| `POST /question` | 请求体 `{"id": "...", "answers": [["选项一"], ...]}`，回答 Agent 的提问；`{"id": "...", "reject": true}` 表示不回答 |
| `GET /oneconnect/devices` | 中枢服务查询 OneConnect 已接入的设备，返回 `{"ok": true, "running": true, "devices": [{"udid": "...", "name": "...", "type": "摄像头", "online": true}]}`。设备管理没有启动时 `running` 为 `false`，`devices` 为空 |
| `GET /oneconnect/events?since=<序号>` | 中枢服务查询设备的上报（有人经过、唤醒上报），返回 `{"ok": true, "epoch": 1790000000000, "seq": 12, "events": [{"seq": 11, "type": "personPassed", "udid": "...", "eventId": "...", "wakeId": "", "score": 0, "loudness": 0, "timestamp": 1790000000000}, ...]}`。`events` 是序号大于 `since` 的上报，按序号从小到大，每条都带有这几个字段：`eventId` 和 `timestamp` 用于有人经过，`wakeId`、`score`、`loudness` 和 `timestamp` 用于唤醒上报，其余字段是 0 或空字符串。应用只保留最近 200 条，`seq` 是目前最大的序号。应用重启后序号从 1 重新开始，`epoch`（编号的批次）随之改变 |

## 流式回答

只要最终结果时用普通的 `/message`；需要看到 Agent 中间做了什么、或者需要文字一边生成一边输出时，用流式的 `/message`。

流式回答的响应是一串事件，每个事件占一行，形如 `data: {...}`，按发生的先后排列，连接关闭表示结束：

| 事件 | 内容 |
|---|---|
| `status` | 这一轮的状态：`busy`（开始）、`retry`（重试，带第几次和原因）、`aborted`（被中止）、`idle`（结束） |
| `reasoning` | 思考内容，每次一小段（`delta`） |
| `tool` | 一次工具调用的状态变化：`pending`、`running`、`completed`、`error`；带工具名、参数、标题和结果 |
| `delta` | 回答文字，每次一小段（`delta`）；`messageId` 用来说明它属于哪一条消息 |
| `permission` / `question` | Agent 请求许可、向用户提问，等待调用方用 `/permission`、`/question` 回答，见下文 |
| `ping` | 没有内容。上游每来一次心跳（约 10 秒）就有一条，壳子用它确认调用方还在 |
| `error` | 回答过程中出错（`message`） |
| `done` | 最后一个事件：`ok`、完整的 `reply`、这一轮推送过的事件数 `events` |

说明两点：

- `tool` 事件里第一次出现的参数可能是空的，因为工具刚被调用时参数还没有生成完；参数生成完后会带着完整参数再发一次。同一次调用按状态各发一次，不会重复。
- 一轮回答里 Agent 可能先说一句话再调用工具，所以 `delta` 里可能包含中间过程的话。只想要最后那段回答时，以 `done` 里的 `reply` 为准，或者按 `done` 里的 `messageId` 挑选。

## 许可请求和提问

Agent 有些操作（例如读取文件）会先请求许可；有时也会向用户提问。这两件事都必须有人回答，否则 Agent 会停下来等，上游最多等 5 分钟。

- 流式回答的调用方会收到 `permission`、`question` 事件，其中 `id` 就是这条请求的编号。用 `/permission`、`/question` 回答时带上同一个 `id`。
- `permission` 事件的 `reply` 有三种：`once` 只允许这一次；`always` 以后遇到同类操作都不再询问；`reject` 拒绝。
- 非流式的 `/message` 收不到这些事件，也就没有人能回答。这种情况下壳子会立即替调用方拒绝，并把原因告诉 Agent，不会让它空等。流式回答的调用方中途断开时同样处理。

## 与 Agent 对话

在电脑上先做端口转发，再用 `tools/chat.py`：

```
hdc fport tcp:8766 tcp:8766
python tools/chat.py --health          查看 Agent 状态
python tools/chat.py 你好              发送一句话：显示调用了什么工具、想了什么，回答逐段出现
python tools/chat.py                   进入多轮对话
python tools/chat.py --final 你好      只输出最后的回答文字（给脚本用）
```

同一次应用运行期间，Agent 记得之前说过的话。板子上带有屏幕时，也可以直接在应用的状态页里输入。

Agent 请求许可或提问时，`chat.py` 会停下来问你，再把你的回答传回去。许可请求的回答方式：直接回车表示允许这一次，输入 `a` 表示以后都允许，输入 `n` 表示拒绝。

端口转发（`hdc fport tcp:8766`）只承载电脑与板子之间的对话；Agent 访问模型服务走板子自己的网络，不经过电脑。

## 启动流程

应用启动时按下面的顺序进行，期间 `GET /health` 返回的 `state` 依次是 `installing`、`starting`、`ready`：

1. 开放本地接口（8766）。
2. 首次启动或者运行时版本变化时，安装运行时。
3. 启动中枢服务（`hub/hub.js`，监听 `127.0.0.1:8767`），等它的 `/health` 返回就绪。数据目录是应用沙箱中的 `hub-data/`。
4. 启动 Agent（OpenDesk）。Agent 只在启动后的头几秒连接中枢服务提供的工具，之后不再重试，所以必须排在第 3 步之后。

两个进程都有看护：Agent 退出时只重启 Agent；中枢服务退出时，先结束 Agent，再重启中枢服务，等它就绪之后重启 Agent。两次尝试之间的间隔从 1 秒开始逐次加长，最长 1 分钟。启动失败时状态为 `failed`，原因显示在板子上的状态页里。应用启动时的第一次启动失败后，要重新启动应用才会再试。运行中的重启失败后，按上述间隔重试。

在电脑上查看板子上的中枢服务，先做端口转发：`hdc fport tcp:8767 tcp:8767`，然后访问 `http://127.0.0.1:8767/health`。

## 目录结构

```
hub-app/
├─ entry/src/main/ets/
│  ├─ entryability/EntryAbility.ets   入口，同时是设备的桌面
│  ├─ pages/Index.ets                 状态页，可直接输入一句话与 Agent 对话；下面是已接入的 OneConnect 设备
│  ├─ pages/OneConnectDevices.ets     设备管理页：发现、配对、移除 OneConnect 设备
│  ├─ agent/
│     ├─ AgentHub.ets                 统一管理：启动顺序、状态、进程退出后重启
│     ├─ HubCoreProcess.ets           启动中枢服务（hub-core）并等待就绪
│     ├─ AgentProcess.ets             启动上游 OpenDesk 的 HTTP 服务并等待就绪
│     ├─ SandboxProcess.ets           上面两个进程的公共部分：创建进程、环境变量、结束进程
│     ├─ AgentRuntime.ets             把安装包里的运行时解压到沙箱（按版本识别，升级时重装）
│     ├─ AgentGateway.ets             提供上面几个接口；保持一条到上游事件流的连接，用来取得过程事件
│     └─ SandboxFiles.ets             文件操作
│  └─ oneconnect/                     OneConnect 设备接入在 ArkTS 一侧的代码：设备管理服务、首页的设备卡片、供中枢服务查询的两个接口
├─ entry/src/main/cpp/                原生库：修改文件权限、启动和结束进程；与 OneConnect 设备管理之间的桥
├─ tools/build.sh                     编译垫片 → 安装依赖 → 构建 → 签名 → 安装
├─ tools/run_log.sh                   启动应用并输出应用日志
└─ tools/syscall_shim.c               系统调用垫片（见下文）
tests/                                在电脑上运行的测试：启动顺序、看护逻辑、设备管理服务和供中枢服务查询的两个接口（运行方法见 tests/load-ets.mjs 的开头）
```

## 构建

1. 生成运行时压缩包，其中包含中枢服务的构建产物。在 `hub-build` 中运行 `python tools/build_runtime.py`：
   第一次运行会下载 Node 和 glibc、取来 OpenDesk、安装依赖并构建；之后 hub-core 更新时再运行，
   只重新构建中枢服务并打包。外部输入的版本固定在 `hub-build/runtime.lock.json`，说明见该脚本的开头。
   生成的 `agent-runtime.zip` 和 `agent-runtime.version` 放到 `entry/src/main/resources/rawfile/`。
   hub-core 更新之后要重新执行这一步，再重新构建应用。
2. 生成 OneConnect 协议核心的库。OneConnect 是与 `smart_hub` 同级的组件，位于 `../../oneconnect`（构建时按这个
   相对位置查找它）。第一次先在 `oneconnect` 中运行 `bash tools/fetch-third-party.sh` 取来第三方源码，再运行
   `bash tools/build-core-arm64.sh ../smart_hub/hub-app/entry/libs/arm64-v8a`，它把 `liboneconnect_core.so` 放到指定的
   目录，这里是本应用的 `entry/libs/arm64-v8a/`。应用构建时要用到这个库，也会编译取来的第三方源码（cJSON）；
   协议核心的源码有改动之后，重新运行后一个命令。说明见 `../../oneconnect/README.md`。
3. 执行 `tools/build.sh`（在 Git Bash 中）。它用到 DevEco Studio、OpenHarmony SDK 和 hdc，默认按 Windows 上的
   标准安装位置查找：`C:\Program Files\Huawei\DevEco Studio`、`%LOCALAPPDATA%\OpenHarmony\Sdk` 下的 `23`、
   PATH 里或 SDK 的 `toolchains` 目录下的 hdc。安装位置不同时，用环境变量指定，写法见脚本开头的说明；
   为了不必每次输入，可以写进 `~/.bashrc`：
   ```
   export DEVECO="/d/Tools/DevEco Studio"
   export HDC="/d/Tools/ohos-sdk/toolchains/hdc.exe"
   ```
   其他可选环境变量：
   - `SKIP_INSTALL=1` 只构建和签名
   - `START=1` 安装后启动应用
   - `SIGN_MODE=debug|system` 签名身份，默认 `system`

## 配置

`cfg/setting.json`（模型地址和密钥）在应用首次启动时生成，之后不随运行时升级而改变。模板是 `rawfile/default-setting.json`，需要填入自己的模型服务信息。中枢服务每次启动时在这个文件里登记它提供给 Agent 的工具，第一次改动之前留有备份 `setting.json.bak`。

应用沙箱（`files` 目录）下的内容：

| 路径 | 内容 | 运行时升级时 |
|---|---|---|
| `rt/`、`cli/`、`node_modules/`、`plugins/`、`hub/` | Node、上游 OpenDesk 及其依赖、中枢服务的构建产物 | 整体替换 |
| `cfg/setting.json` | 模型地址和密钥 | 保留 |
| `hub-data/` | 中枢服务的数据：设备状态、场景库、日志等 | 保留 |
| `workspace/` | Agent 的工作目录 | 保留 |
| `logs/` | `agent.log`、`hub-core.log` | 保留 |

## 板子的网络

Agent 通过板子自己的网络访问模型服务，不使用代理。板子没有网络时，先恢复板子的网络，再启动应用；`logs/agent.log` 里的连接错误（`ECONNREFUSED`、`ENOTFOUND`、`ETIMEDOUT`）都从板子的网络查起。

开发板经网线使用电脑共享的网络：电脑的有线网卡开启 Internet 连接共享，板子的 `eth0` 自动获取地址。电脑上的共享停止工作时，电脑仍保留 `192.168.137.1`，但板子拿不到地址，也出不了网。在电脑上确认共享是否在工作：

```
Get-Service ipnat                      # 应为 Running
Get-NetUDPEndpoint -LocalPort 67       # 应有 1 个监听
```

板子能否出网，用 `hub-build/tools/device/net_check.js` 自检（检查 DNS、TCP 和到模型服务的 HTTPS，不携带密钥）。
板子不是经电脑共享上网时，把它的网关地址作为参数给出，写法见该脚本的开头。

## 已知限制

- **应用不会开机自启，需要启动一次。** 这一点与 TVAgent 相同（在控制中枢上也是点击图标启动，不是开机启动）。启动后它会持续运行：在 RK3566 开发板上实测连续运行 73 分钟以上，退到后台 2 分钟后仍能正常对话。开发板上用下面的命令启动：
  `hdc shell aa start -b com.aihome.hub -a EntryAbility`
- **系统调用名单。** 应用进程只能使用系统允许的系统调用。Node 启动时会探测一个不在名单内的调用（io_uring），因此需要 `tools/syscall_shim.c` 编译出的垫片，让这次探测返回“不支持”。名单因系统版本而异，更换目标设备后需要重新确认。
- **主线程不能长时间阻塞。** 系统会结束主线程连续阻塞超过 6 秒的应用。
- **板子上的状态页不能回答许可请求和提问。** 它使用的是非流式的 `/message`，Agent 请求许可时会被壳子自动拒绝，Agent 会在回答里说明没有获得许可。需要在板子上直接回答，要把状态页改成流式的（尚未做）。
