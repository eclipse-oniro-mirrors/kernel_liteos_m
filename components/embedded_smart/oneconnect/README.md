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
| `device/` | 设备端：让一台设备能被控制端接入 |
| `device/linux/virtual_camera/` | Linux 设备的参考实现，也是在电脑上测试时充当对端的虚拟摄像头：用官方的设备侧组件加上几份补丁组成。说明见 `device/linux/virtual_camera/README.md` |
| `tests/pc/` | 设备管理的电脑版测试 |
| `tools/` | 拉取第三方源码、生成协议核心的库等脚本 |
| `third_party/` | 协议核心依赖的第三方源码（mbedtls、libcoap、cJSON、securec、googletest），由脚本拉取，不入库 |

瘦设备一侧的代码（官方设备侧组件在 OpenHarmony 小型系统上的补丁，以及摄像头里实现约定的代码）和控制端、设备之间
的约定文档，以后搬进 `device/ohos_small/` 和 `docs/`。以后如果有富设备要作为设备被接入，在 `device/` 下加一个
`ohos_standard/` 目录。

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

## 生成控制中枢上使用的协议核心

在 Windows 上用 Git Bash，从本目录执行：

```bash
bash tools/build-core-arm64.sh                 # 只构建，库留在 controller/core/build/ohos-arm64/
bash tools/build-core-arm64.sh <输出目录>       # 构建后另外把库复制到 <输出目录>
```

脚本用 OpenHarmony SDK 的工具链编译协议核心，得到 `liboneconnect_core.so`。使用它的应用把这个库放进自己的安装包，
所以输出目录由应用指定。SDK 默认按 Windows 上的标准安装位置查找（`%LOCALAPPDATA%\OpenHarmony\Sdk` 下的 `23`），
位置不同时用环境变量 `OHOS_SDK_HOME` 指定 SDK 根目录。协议核心的源码有改动后要重新执行。
