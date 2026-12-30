# OneConnect 设备互联（oneconnect）

OneConnect 让局域网里的设备互相连接：控制端发现设备、为它配网并配对，然后向它发指令、接收它的上报。
这个目录是 OneConnect 的代码，不依赖任何一个应用。要接入设备的应用取用控制端的部分，要被接入的设备取用设备端的部分，
两边遵守同一份约定。

## 两类角色和三种设备

OneConnect 里有发起控制的一方（控制端）和被控制的一方（设备端）。设备按它运行的系统分为三种，三种设备的差别在于
用哪个系统的接口、怎样编译；设备身份、指令、事件、取图这些约定是同一份。

| 设备 | 运行的系统 | 例子 | OneConnect 在它上面是什么 |
|---|---|---|---|
| 富设备 | OpenHarmony 标准系统 | 控制中枢 | 协议核心编成库，应用通过原生桥使用它 |
| 瘦设备 | OpenHarmony 小型系统 | 摄像头这类小板子 | 官方设备侧组件的补丁，以及设备自己实现约定的代码 |
| Linux 设备 | Linux | 电脑上的虚拟摄像头 | 官方设备侧组件的 Linux 版补丁，以及一个参考实现 |

## 目录

| 目录 | 内容 |
|---|---|
| `controller/` | 控制端：发现、接入并使用别的设备 |
| `controller/core/` | 协议核心（C、C++）：发现设备、配对与凭据签发、连接会话、订阅设备上报、日志开关。对外接口见 `controller/core/docs/api.md` |
| `controller/management/` | 设备管理（C++）：把配对、连接、探活、移除的次序和状态收在一处，保存已接入设备的记录，送出事件和状态快照 |
| `controller/ohos_standard/` | 富设备上给 OpenHarmony 应用用的原生桥 `liboneconnect_napi.so`：应用与设备管理之间，只做线程切换、参数编组和启动、停止 |
| `docs/` | 控制端和设备都要遵守的约定：设备接入标准，以及身份、命令、事件、取图、语音、实时画面的约定。见 `docs/README.md` |
| `device/` | 设备端：让一台设备能被控制端接入 |
| `device/linux/virtual_camera/` | Linux 设备的参考实现，也是在电脑上测试时充当对端的虚拟摄像头：用官方的设备侧组件加上几份补丁组成。说明见 `device/linux/virtual_camera/README.md` |
| `tests/pc/` | 设备管理的电脑版测试 |
| `tools/` | 拉取第三方源码、生成协议核心的库等脚本 |
| `third_party/` | 协议核心依赖的第三方源码（mbedtls、libcoap、cJSON、securec、googletest），由脚本拉取，不入库 |

瘦设备一侧的代码（官方设备侧组件在 OpenHarmony 小型系统上的补丁，以及摄像头里实现约定的代码）以后搬进
`device/ohos_small/`。以后如果有富设备要作为设备被接入，在 `device/` 下加一个 `ohos_standard/` 目录。

控制端的应用带走的是 `controller/` 下的三部分：`controller/core/` 编成协议核心库，另外两部分编进原生桥。
`tests/` 和 `device/` 只在开发和测试时使用，不进入控制端的应用。

## 准备

在 WSL 或 Linux 里，从本目录执行：

```bash
bash tools/fetch-third-party.sh
```

要求 cmake 3.16 或更高、Ninja、gcc 11 或更高。各部分的详细要求见 `controller/core/README.md` 和
`device/linux/virtual_camera/README.md`。

## 编译和测试协议核心

在 WSL 或 Linux 里，从本目录执行：

```bash
bash controller/core/build.sh --no-test   # 只编译电脑版
bash controller/core/build.sh             # 编译并运行快速回路测试（不含端到端测试）
bash controller/core/build.sh --e2e       # 另外构建虚拟摄像头，运行全部测试，含端到端测试
```

端到端测试以虚拟摄像头为对端。构建虚拟摄像头需要环境变量 `VC_SDK_SRC` 指向官方设备侧组件
（`communication_iot_connect`）的一份克隆，写法见 `device/linux/virtual_camera/README.md`。

## 测试设备管理

设备管理的测试分两部分，与打进应用安装包的是同一份源码。

设备管理本身（配对、连接、探活、移除的次序和状态）在电脑上用 C++ 测试。在 WSL 或 Linux 里，从本目录执行：

```bash
bash tests/pc/build.sh         # 单元测试：设备列表模型、已接入设备记录、上报解析、设备特征的读取
bash tests/pc/build.sh --e2e   # 另跑端到端测试：设备管理对真实的虚拟摄像头进程
```

端到端测试需要协议核心的电脑版产物和虚拟摄像头，二者由上一节的 `bash controller/core/build.sh --e2e` 生成。

设备管理服务（什么时候启动和停止，事件怎样送给各个页面）的测试放在应用里，见下面「在应用里使用」。

## 生成控制中枢上使用的协议核心

在 Windows 上用 Git Bash，从本目录执行：

```bash
bash tools/build-core-arm64.sh                 # 只构建，库留在 controller/core/build/ohos-arm64/
bash tools/build-core-arm64.sh <输出目录>       # 构建后另外把库复制到 <输出目录>
```

脚本用 OpenHarmony SDK 的工具链编译协议核心，得到 `liboneconnect_core.so`。使用它的应用把这个库放进自己的安装包，
所以输出目录由应用指定。SDK 默认按 Windows 上的标准安装位置查找（`%LOCALAPPDATA%\OpenHarmony\Sdk` 下的 `23`），
位置不同时用环境变量 `OHOS_SDK_HOME` 指定 SDK 根目录。协议核心的源码有改动后要重新执行。

## 在应用里使用

以 smart_hub 的应用（`hub-app`）为例，它目前是唯一的控制端。应用里与 OneConnect 有关的文件位于
`smart_hub/hub-app/entry/src/main/` 下：

| 位置 | 内容 |
|---|---|
| `ets/oneconnect/OneConnectNative.ets` | 原生桥在 ArkTS 一侧的包装：调用桥的方法，把 JSON 字符串解析成带类型的对象 |
| `ets/oneconnect/DeviceService.ets` | 设备管理服务：界面上使用设备管理的唯一入口 |
| `ets/oneconnect/DeviceView.ets` | 设备的连接状态在界面上的说法和颜色 |
| `ets/oneconnect/PairedDeviceCards.ets` | 首页上的「已接入设备」：每台已配对的设备一张卡片，下面是进入设备管理页的按钮 |
| `ets/pages/OneConnectDevices.ets` | 设备管理页：发现、配对、移除设备 |
| `cpp/types/liboneconnect_napi/` | 桥的类型声明 |

应用怎样使用它：

- **一份设备管理**：设备管理在进程里只有一份，协议核心随它初始化和释放。它不属于某一个页面，由设备管理服务持有；
  首页的设备卡片和设备管理页都向服务登记，从它那里得到事件和状态快照。
- **什么时候运行**：首页显示期间（也就是应用打开之后），设备管理一直运行，应用退到后台时也不停止。
- **控制端的身份和记录**：保存在应用沙箱的 `files/oneconnect/` 下。一台设备同一时间只保存一个控制端的配对凭据，
  所以换了应用（换了一份记录）之后，要在新应用里重新配对。设备因为已接入另一个控制端而拒绝配对时，设备管理页
  会说明原因。
- **接口和事件**：桥的接口见 `smart_hub/hub-app/entry/src/main/cpp/types/liboneconnect_napi/Index.d.ts`，事件和状态快照的
  形状见 `controller/management/controller/device_controller.h` 的文件头。
- **日志**：协议日志和界面的日志写进 hilog，域 `0x0C06`，标签 `OneConnectApp`。
- **测试**：设备管理服务有电脑上的测试，和应用自己的测试放在一起。在 `hub-app` 目录下执行：

  ```bash
  node --import ./tests/load-ets.mjs --test tests/oneconnect-device-service.test.mjs
  ```

## 接入应用的改动

以 smart_hub 的应用为例，接入时要改应用里的这几处：

- `hub-app/entry/src/main/cpp/CMakeLists.txt` 指出协议核心库所在的目录，并用 `add_subdirectory` 引入
  `controller/ohos_standard/CMakeLists.txt`，构建应用时编译出 `liboneconnect_napi.so`。构建时要求 `oneconnect/` 与
  `smart_hub/` 在同一级。
- `hub-app/entry/oh-package.json5` 登记桥的类型声明所在的包。
- `hub-app/entry/src/main/resources/base/profile/main_pages.json` 登记设备管理页。
- 首页（`hub-app/entry/src/main/ets/pages/Index.ets`）在状态和对话部分的下面放入 `PairedDeviceCards` 组件。

## 验证界面

原生桥、首页的设备卡片、设备管理页，以及它们对设备管理服务的使用，没有电脑上的测试，按下面的清单在设备上验证。
虚拟摄像头要在电脑上运行，做法见 `device/linux/virtual_camera/README.md`。验证前先结束设备上其他使用 OneConnect 的
应用，同一台设备上同时运行两个控制端的影响没有验证过。

1. 打开应用：首页显示「已接入设备」。已配对的设备各有一张卡片，写着名称、类型和连接状态；没有设备时显示
   「还没有接入设备」。卡片下面是「设备管理」按钮。
2. 按下「设备管理」进入设备管理页：自动开始扫描，状态行依次显示「正在扫描局域网…」和扫描结果。
3. 在设备管理页配对虚拟摄像头：按下「配对」后按钮换成「配对中…」，设备随后出现在「已接入设备」里，状态为「在线」。
4. 按「返回」回到首页：多了一张这台设备的卡片。再进入设备管理页，设备直接列在「已接入设备」里。
5. 按 Home 键让应用退到后台，过一会儿再回到应用：首页的卡片仍然显示设备的连接状态。
6. 结束应用后重新启动，再进入设备管理页：设备仍在「已接入设备」里，并回到「在线」。
7. 在设备管理页按下「移除」：设备从列表里消失，并提示已经移除；回到首页，卡片也随之消失。再配对一次能够成功。
8. 对一台已经接入其他控制端的设备按下「配对」：提示这台设备已接入另一个应用。
9. 在设备管理页，遥控器的方向键能在各按钮之间移动焦点，「确定」触发聚焦的按钮；页面打开后焦点在「重新扫描」上，
   扫描发现设备后焦点移到第一台设备的「配对」上。

首页上的卡片和按钮目前只支持点击，点卡片没有操作。
