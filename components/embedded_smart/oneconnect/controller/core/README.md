# oneconnect_core：OneConnect 协议核心

控制中枢充当 OneConnect 控制端的协议核心库：
发现设备、PIN 码配对、订阅设备上报、协议日志开关。同一套源码出两种构建：
电脑版（自动化测试用）与控制中枢 arm64 动态库（应用经 NAPI 调用）。

- 对外接口文档：[docs/api.md](docs/api.md)
- 移植来源与改动记录：[docs/porting-notes.md](docs/porting-notes.md)

代码主体移植自 OpenHarmony 开源组件 `communication_iot_management`
（OpenHarmony-5.1.0-Release 分支）的 C++ 控制端核心；上游的文件名与布局
保留，便于比对。

## 准备

第三方源码（mbedtls 3.6.0、libcoap 4.3.4、cJSON、libsec、googletest
1.13.0）不入库，先在 WSL 里拉取（仓库根目录执行一次）：

```bash
bash tools/fetch-third-party.sh
```

## 电脑版：一条命令编译并测试（WSL）

```bash
cd controller/core
bash build.sh            # 配置 + 编译 + 快速回路测试（不含 e2e）
bash build.sh --no-test  # 只编译
bash build.sh --e2e      # 顺带构建虚拟摄像头 + 全量测试（含发现/配对/事件/解除配对 e2e）
```

`--e2e` 需要环境变量 `VC_SDK_SRC` 指向上游 `communication_iot_connect` 共享
克隆（只读；例如本机 `/mnt/d/docs/smart_home/OneConnect/communication_iot_connect`，
见 `device/linux/virtual_camera/README.md`）。虚拟摄像头已构建过则增量构建；改了
`device/linux/virtual_camera/patches/` 或上游克隆时，删掉仓库根的 `build/virtual_camera`
再跑。

`build.sh` 等价于：

```bash
cmake -S . -B build/pc -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/pc
ctest --test-dir build/pc --output-on-failure -LE e2e   # 快速回路排除 e2e
```

要求：cmake ≥ 3.16、Ninja、gcc（WSL Ubuntu-22.04 下 gcc 11.4 实测通过）。

只跑测试（已编译过）：

```bash
ctest --test-dir build/pc --output-on-failure -LE e2e   # 快速回路
ctest --test-dir build/pc -L e2e --output-on-failure     # 仅 e2e（发现 + 配对 + 事件 + 解除配对）
```

产物：`build/pc/liboneconnect_core.so` + `build/pc/oneconnect_core_tests`
+ `build/pc/oneconnect_discovery_e2e_tests`
+ `build/pc/oneconnect_pairing_e2e_tests`
+ `build/pc/oneconnect_event_e2e_tests`
+ `build/pc/oneconnect_unpair_e2e_tests` + `build/pc/controller_cli`。

### 测试分两层（都只经对外接口，规格的测试决定）

- **快速回路**（`oneconnect_core_tests`，秒级）：生命周期（初始化、日志
  开关、释放）、未初始化拦截、不带 CoAP 位的扫描请求明确报不支持、
  日志开关真实控制移植代码输出（含级别过滤）、键值根目录配置、
  配对凭据接缝、配对入口 `ConfigureNetwork` 的无设备路径（凭据来源缺失/
  签发方拒签/设备不在发现缓存/网络边缘），以及默认签发方的凭据格式契约。
- **发现 e2e**（`oneconnect_discovery_e2e_tests`，打 `e2e` 标签，每轮
  ~30 秒）：对端是**真实的虚拟摄像头进程**（官方设备侧组件的构建，不
  mock），fixture 负责起停实例。覆盖：无设备时空结果正常收尾、单实例
  发现（设备标识/类型/协议/地址，名称字段按官方行为为空）、双实例都
  被列出、协议日志打印发现的请求与应答。虚拟摄像头二进制的位置经
  环境变量 `ONECONNECT_VC_BIN` 覆盖，默认仓库根 `build/virtual_camera/`
  下的构建产物——以后把对端换成真实摄像头走同一个口子。
- **配对 e2e**（`oneconnect_pairing_e2e_tests`，打 `e2e` 标签，整轮实测
  ~6 分钟）：同一台真实虚拟摄像头进程作对端（含无云部署的
  0040/0090/0100/0110 四枚补丁，见 `device/linux/virtual_camera/patches/README.md`），
  六个场景——固定 PIN 配对且设备进已配对态、配对后立即建会话、换凭据
  来源不改协议流程、错误 PIN 明确失败可重试、另一台控制端被拒
  （`controller_cli` 独立进程扮演，含设备侧 peer 过期等待 ~100 秒，是
  整轮时长的大头）、双端重启后无需重新配对会话重建。`controller_cli`
  位置经环境变量 `ONECONNECT_CONTROLLER_CLI` 覆盖。
- **事件上报 e2e**（`oneconnect_event_e2e_tests`，打 `e2e` 标签，整轮实测
  ~100 秒）：配对建会话后订阅事件、发一条指令激活设备侧会话（见
  `docs/api.md`「订阅后先发一条指令」），再经虚拟摄像头的 stdin 行协议
  触发上报。三个场景——单发按契约形状（服务/事件标识、唯一 eventId、
  时间戳、seq，断言 `docs/contracts/person-passed-event.md` 的跨项目契约）、
  50 连发按序全收不丢失、未配对设备的上报被忽略（静默 + 已配对设备
  阳性对照）。
- **解除配对 e2e**（`oneconnect_unpair_e2e_tests`，打 `e2e` 标签，整轮实测
  ~150 秒）：配对建会话后发「解除配对」命令（契约见
  `docs/contracts/unpair-command.md`，指令载荷即 05 遗留的载荷对齐结论：
  customSecData 的**字符状态数组**形状）。三个场景——命令链路（回执经
  官方反馈环到达订阅观察者、设备恢复清配对数据并以进程退出模拟重启）、
  恢复与重配（重启后的设备对陌生控制端处于未配对态、重扫在列、重新 PIN
  配对建会话、事件链恢复）、非法特征值被拒（无恢复、进程存活）。同机
  e2e 的注意点（重配前先退订停 5683 监听）见 `docs/api.md` 能力三。
- **`controller_cli`**（测试执行体，也是 06 上板前手动联调的雏形）：
  独立进程扮演一个控制端，`--kv-root` 决定身份（PUUID 及其派生的
  uidHash 都来自它），动作 `scan`/`pair`/`connect`/`unpair`/`watch` 的用法见其
  文件头注释（`watch` 订阅设备上报并打印一段时间，中转链路的预演与真机冒烟用）；`pair` 在网线上有并行 OneConnect 设备时必须给 `--sn` 按
  脱敏 sn 选目标（发现应答里只有折叠后的 sn）。

### WSL 的网络形态（组播边界）

本机 WSL 自 2026-12-05 起是 mirrored 镜像网络（此前是 NAT）。两种形态下发现
e2e 都是 WSL 内两进程间通信（控制端与虚拟摄像头同机，链路本身全覆盖），设计不变。
镜像模式的影响：Windows 侧应用也会参与发现，物理局域网上的 OneConnect 设备也可能
被发现——按设备**数量**断言的 e2e（发现）要求测试时网络安静，没有并行的联调
实例或真机。控制中枢与虚拟摄像头同处真实局域网的验证在 06、07 号任务上板联调：
本机的电脑热点网卡没有被镜像进 WSL，上板走的是 `device/linux/virtual_camera/README.md`
第七节的局域网中转。

## 控制中枢 arm64 版（OpenHarmony native SDK）

在 Windows 侧（Git Bash / PowerShell）执行，SDK 为 OpenHarmony 6.1.0.31
native（API 23，clang 15，目标 aarch64-linux-ohos）：

```bash
export OHOS_SDK_HOME="C:/Users/<用户名>/AppData/Local/OpenHarmony/Sdk"
SDK="$OHOS_SDK_HOME/23/native"
export PATH="$SDK/build-tools/cmake/bin:$PATH"   # 让 cmake 找到 ninja.exe

"$SDK/build-tools/cmake/bin/cmake.exe" -S oneconnect_core \
    -B controller/core/build/ohos-arm64 -G Ninja \
    -C controller/core/cmake/ohos-arm64-init.cmake
"$SDK/build-tools/cmake/bin/cmake.exe" --build controller/core/build/ohos-arm64
```

- 工具链路径经环境变量 `OHOS_SDK_HOME` 传入（指向含 `23/native` 的 SDK
  根目录），未设置时 `ohos-arm64-init.cmake` 直接报错；目标架构等在
  该文件里（`OHOS_ARCH=arm64-v8a`、`OHOS_STL=c++_shared`）。
- 产物：`build/ohos-arm64/liboneconnect_core.so`（ELF64 AArch64，链接
  `libc++_shared.so`），静态依赖（libcoap/mbedtls/cJSON/libsec）已编进
  归档并链入库。本机实测可完整编译链接。
- 测试目标只在电脑版构建（初始化缓存里已置 `ONECONNECT_BUILD_TESTS=OFF`）。

## 日志

协议日志默认输出到 stderr（`[IotcManagement][函数名]:消息`），运行期由
对外接口控制（`include/oneconnect_log.h`）：

```cpp
SetProtocolLogEnabled(false);         // 总开关
SetProtocolLogLevel(LogLevel::WARN);  // 级别门槛
SetProtocolLogOutput(fn);             // 可替换输出端（如 ArkTS hilog）
```

上游格式串里的 `%{public}`/`%{private}` 隐私标记在输出前剥除。详见
[docs/api.md](docs/api.md)「能力四」。

## 目录结构

```
controller/core/
├── include/        对外接口（上游 inner_api/inner_kits 头 + oneconnect_* 新增）
├── src/            进程内装配层（取代上游 services）+ 日志开关/配置/凭据接缝实现
├── common/         移植自上游 common（工具、常量、日志宏的适配）
├── core/           移植自上游 core（adapter/{coap,crypto,kv,net}, connect_adapter,
│                   device_add/api, device_mgr, home_base/{coap,speke,db}）
├── tests/public/   公共接口测试（googletest）
├── cmake/          arm64 初始化缓存、mbedtls 源码清单
└── build.sh        电脑版一条命令构建
```
