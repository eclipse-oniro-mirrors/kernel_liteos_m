# SmartHome 测试模拟器

一个网页版的测试模拟器，对接家用智能中枢服务（hub-core）：

- **左侧**：按房间列出每台模拟设备，可以模拟设备侧的状态变化（开关、亮度、门磁、门锁、雷达、照度、空调、烟感等）、触发设备事件（如烟雾报警），也可以让设备离线或重新上线；下方是情境表的实时信号，可直接写入或删除任意信号（如 `room.study.activity`、`home.mode`），并显示规则信号。
- **右侧**：四个房间（玄关、书房、客厅、厨房）的平面图，实时显示设备状态：灯亮时房间发光并显示亮度、门磁打开、门锁解锁、雷达有人、摄像头拍摄、空调运行温度、油烟机/新风运行、烟感报警等；底部左边是设备事件日志（区分中枢动作和设备侧变化），右边是 **Agent 对话**窗口，打字即可与 Agent 对话（Enter 发送，Shift+Enter 换行，等待时可点“取消”中止当前这一轮）。对话以中控屏身份（`panel`，成员 `owner`）提交到 hub-core 的 `/message`，Agent 控制设备时仍经过统一仲裁模块，结果会实时反映到房间视图和事件日志里。

页面通过 hub-core 的 `/sim/*` 本地接口读写状态，模拟器的写入与真实设备走同一条处理路径：设备状态变化会写入情境表、触发规则信号和主动服务场景。

## 运行

先启动 hub-core（参考 `../hub-core/README.md`），再启动模拟器：

```
node server.mjs --hub http://127.0.0.1:8767 --port 8780
```

然后在浏览器打开 `http://127.0.0.1:8780`。

| 参数 | 缺省值 | 含义 |
|---|---|---|
| `--port <端口>` | `8780` | 模拟器网页的端口 |
| `--hub <地址>` | 环境变量 `HUB_URL`，没有时为 `http://127.0.0.1:8767` | 中枢服务的地址，模拟器把 `/api/*` 转发到它的 `/sim/*` |

没有第三方依赖，只需要 Node.js 22 或更高版本。

### 在电脑上对接本地运行的 hub-core

`hub-core/README.md` 提醒：这台电脑上的 8766 和 8767 端口可能已经用 `hdc fport` 转发到了开发板。在电脑上手工启动 hub-core 时，请用其他端口，例如：

```
cd ../hub-core
node dist/hub.js --data-dir .tmp/sim-data --port 8877
cd ../simulator
node server.mjs --hub http://127.0.0.1:8877 --port 8780
```

### 对接开发板上的 hub-core

把更新后的 hub-core 打包并安装到开发板后，先转发端口，再让模拟器指向转发出来的端口即可：

```
hdc fport tcp:8767 tcp:8767
node server.mjs --hub http://127.0.0.1:8767 --port 8780
```

## 目录

| 文件 | 内容 |
|---|---|
| `server.mjs` | 静态文件服务器，并把 `/api/*` 代理到 hub-core 的 `/sim/*` |
| `public/index.html` | 页面骨架 |
| `public/style.css` | 样式与房间平面图、图标动画 |
| `public/app.js` | 轮询状态、渲染设备与房间、提交模拟操作 |

## 与 hub-core 的接口约定

模拟器只调用 hub-core 的 `/sim` 接口（只监听 `127.0.0.1`）：

| 接口 | 作用 |
|---|---|
| `GET /sim/state` | 设备（含能力与状态）、设备组、房间、情境表信号、规则信号、最近 200 条设备事件 |
| `POST /sim/device/state` | `{ deviceId, values }`，模拟设备侧的状态变化 |
| `POST /sim/device/event` | `{ deviceId, name, params? }`，模拟设备上报事件 |
| `POST /sim/device/online` | `{ deviceId, online }`，模拟设备离线或上线 |
| `POST /sim/signal` | `{ key, value, ttlMs? }`，直接写入情境表信号，来源记为 `simulator` |
| `POST /sim/signal/delete` | `{ key }`，删除一个信号 |

Agent 对话窗口使用 hub-core 的 `POST /message`（请求体 `{ text, identity }`，身份为中控屏 `panel`、成员 `owner`）和 `POST /cancel`；模拟器服务器的 `POST /api/chat`、`POST /api/chat/cancel` 把这两个请求转发过去。对话历史保存在浏览器的 `localStorage` 中，清空对话只清页面记录，不重置 Agent 的上下文。
