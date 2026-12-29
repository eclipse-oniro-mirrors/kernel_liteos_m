# 虚拟摄像头（virtual_camera）

把 OneConnect 官方设备侧组件（`communication_iot_connect`）编成 Linux 程序，
当「Wi-Fi 单模瘦设备」跑在 WSL 里：它会以官方协议在局域网发现请求下应答，
作为控制中枢端（03 发现、04 配对、05 事件上报）开发用的测试替身，真实摄像头就绪
之前不依赖硬件。

协议行为全部来自官方 SDK 自己的代码路径：程序本体只是一个很小的启动器（照
官方样例 `applications_sample_iot_connect_samples/wifi/liteos/ws63/iotc_oh_demo_wifi.c`
的结构初始化 SDK），发现应答由 SDK 的 LAN_SEARCH 服务发出。对上游源码的所有
改动都以补丁形式放在 `patches/`（见其中的 README），共享克隆
`D:\docs\smart_home\OneConnect\communication_iot_connect` 只读不改。

## 一、构建（只在 WSL 里）

前置：WSL Ubuntu-22.04；cmake 3.31 与 ninja 在 `~/.local/bin`（登录 shell 的
PATH 里）；gcc/g++ 11、make、python3 已装；已执行过一次第三方源码拉取：

```bash
bash tools/fetch-third-party.sh        # 在仓库根目录，只需一次
```

然后配置并构建（也是 `bash device/linux/virtual_camera/tools/check_discovery.sh` 自动做的）。
上游克隆的位置经环境变量 `VC_SDK_SRC` 传入（或 cmake `-DVC_SDK_SRC=`；
不内置任何机器的路径）：

```bash
export PATH="$HOME/.local/bin:$PATH"
export VC_SDK_SRC=/mnt/d/docs/smart_home/OneConnect/communication_iot_connect
cmake -S virtual_camera -B build/virtual_camera -G Ninja
cmake --build build/virtual_camera
```

构建时会把上游 SDK 整棵源码树复制到 `build/virtual_camera/iot_connect_src`，
套用 `device/linux/virtual_camera/patches/` 下的补丁后再编译，所以上游克隆不会被改动。
产物：

- `build/virtual_camera/virtual_camera` — 虚拟摄像头程序（入口程序）
- `build/virtual_camera/iot_connect_build/libiotc_device.so` — 官方设备侧组件

## 二、运行

```bash
./build/virtual_camera/virtual_camera --sn VC-2026-000001 --prod-id 00414 \
    --name 虚拟摄像头 --data-dir /tmp/virtual_camera/iotc
```

启动后按 Ctrl-C（或发 SIGTERM）即优雅退出。启动头一行会打印当前身份。

### stdin 行协议（联调与测试的触发通道）

启动后从 stdin 逐行读命令（05 号任务起；e2e 夹具经管道注入，手动联调
直接敲）：

| 命令 | 效果 |
| --- | --- |
| `person` | 上报一次「有人经过」事件（载荷契约见 `docs/events/person-passed-event.md`） |
| `burst <N>` | 连发 N 次该事件（密集上报测试，1-1000） |
| `wake [分数 [音量]]` | 上报一次唤醒（载荷契约见 `docs/events/wake-event.md`；分数、音量缺省 80、30） |
| `speaker on\|off` | 声明有没有扬声器（缺省 `on`）；联调用，真实摄像头没有扬声器。控制中枢读到一次就记住，改过之后要重新打开控制中枢应用才生效 |

未配对时调用无副作用（SDK 只向会话活跃的控制端发送；见事件定义文档
第 4 节的设备侧前提）。

### 经网络的命令（控制端发来，07 号任务起）

| 命令 | 效果 |
| --- | --- |
| `[{"sid":"switch","data":{"on":1}}]`（customSecData 通道） | 官方样例的开关指令：置位 g_switchState，PUT 成功后设备回读并向会话活跃控制端上报新状态（官方反馈环） |
| `[{"sid":"cust.unpair","data":{"unpair":1}}]`（customSecData 通道） | 「解除配对」（契约见 `docs/commands/unpair-command.md`）：受理（应答 errcode 0 + 回读回执）后约 1 秒执行恢复（`IotcOhRestore` 清配对数据），随后**进程退出**——以退出模拟设备重启，e2e 夹具/联调方需再起同数据目录的实例模拟重启回来；特征值非 1 一律拒绝（无副作用） |

### 可配置项（命令行优先于环境变量）

| 命令行 | 环境变量 | 默认值 | 说明 |
| --- | --- | --- | --- |
| `--sn` | `VC_SN` | `VC-2026-000001` | 序列号（1-39 字符；应答里的 sn 会按官方规则脱敏） |
| `--prod-id` | `VC_PROD_ID` | `00414` | 产品标识（SDK 要求恰好 5 个字符，官方样例值） |
| `--name` | `VC_NAME` | `虚拟摄像头` | 设备名称（1-31 字符） |
| `--dev-type-id` | `VC_DEV_TYPE_ID` | `1414` | 设备类型（恰好 4 个字符，官方样例值） |
| `--pin` | `VC_PIN` | `01234567` | 配网 PIN（官方样例值，04 配对任务用） |
| `--data-dir` | `VC_DATA_DIR` | `/tmp/virtual_camera/iotc` | SDK 持久化数据目录（配对凭据等） |
| `--log-level` | `VC_LOG_LEVEL` | `5` | SDK 日志等级 0-6（5=INFO，6=DEBUG） |
| `--snapshot-bind` | `VC_SNAPSHOT_BIND` | `127.0.0.3` | 取图接口监听的 IPv4 地址，见下一小节 |

注意：

- **并排跑两个实例时必须各给一个 `--data-dir`**（否则两个实例争同一份持久化
  数据）；身份（sn/prodId/name）也应不同，否则发现应答分不出彼此。
- 序列号/产品标识等长度不满足 SDK 校验时，程序启动即报错退出，不会起服务。
- `--data-dir` 会按需逐级创建；删掉该目录即回到出厂状态（未配对）。

### 媒体接口：取图（08 号任务起）与语音（06 号任务起）

控制中枢向设备的 TCP 8080 端口发 HTTP 请求：取图 `GET /snapshot.jpg`、音频上行
`GET /audio`、音频下行 `POST /speech`。线上的约定是两个项目共用的，取图见
`docs/media/snapshot-image.md`、语音见 `docs/media/voice-channel.md`；虚拟摄像头
是它们在设备侧的参考实现（`src/snapshot_server.c`）。取图返回一幅固定的图片
（`src/snapshot.jpg`，由 `tools/make_snapshot.py` 生成）；音频上行送出一段固定的录音
（`src/uplink.pcm`，16 kHz、16 位、单声道约 5.6 秒的中文真人语音，分小段流式送出、
送完关连接）；音频下行收完整的正文后把收到的字节数写进日志，不播放。两者都在构建时
转成 C 数组。

- 接口校验请求方（契约 v3）：请求头里要带着用配对凭据算出的令牌，不带令牌或者令牌
  不对时应答 401；虚拟摄像头还没有配对时，带任何令牌都应答 401。它默认仍只监听回环
  地址 `127.0.0.3`（与桥访问虚拟摄像头用的地址一致）：它只在 WSL 内可见，局域网里的
  其他设备到不了。上板联调时，控制中枢的取图连接经局域网中转和桥转进来（第七节）。要让
  控制中枢直接访问时，用 `--snapshot-bind <网卡地址>`。
- 同一台电脑上并排跑多个实例时，只有第一个能监听 8080 端口；其余实例在日志里写明
  监听失败，协议功能照常可用。
- 核对应答：`python3 device/linux/virtual_camera/tools/check_snapshot.py [--host 地址] [--token 令牌]`。
  不带 `--token` 时检查不带令牌和令牌错误的请求都被拒绝；带上 `--token`（用虚拟摄像头
  的配对凭据算出的令牌）时，另外检查带正确令牌的请求能取到画面。令牌的算法见契约
  第 4 节；配对之后，虚拟摄像头在日志里写出一行 `pairing credential changed; snapshot
  requests must now carry …`，后面跟着当前的令牌，可以直接拿来用。

## 三、发一次官方发现请求

另开一个终端（同一个 WSL 里即可）：

```bash
python3 device/linux/virtual_camera/tools/discover.py
```

它发出的是控制端官方的发现请求——组播 CoAP（NON，GET）
`coap://238.100.0.0:5683/.well-known/core?st=ohCloudSetup`
（参数取自官方控制端 `communication_iot_management` 的
`core/home_base/coap/iotc_coap_constant.h` 与 `coap_oh_device_info_builder.cpp`，
带 PUUID 选项 2056，等待 5 秒）。设备侧 LAN_SEARCH 服务收到后，会以非确认
应答回一段 JSON，工具解析后打印「设备标识 devId」与「设备信息 devInfo」：

```
[discover] 收到应答，来自 172.17.137.172:5683：
{
  "errcode": 0,
  "devId": "",
  "devInfo": {
    "sn": "VC-*001",
    "devType": "1414",
    "manu": "116",
    "prodId": "00414",
    "protType": 1,
    "discType": 100
  },
  "services": [ { "st": "switch", "sid": "switch" } ]
}
[discover] 设备标识 devId=''，设备信息 sn='VC-*001' prodId='00414' ...
```

字段说明（均为官方 SDK 应答的原样内容）：

- `devId`：设备标识。新设备（未配对/未配网）为空串；控制端 `CloudSetup/v2`
  交付凭据后才会有值（04 号任务）。
- `devInfo.sn`：序列号按官方脱敏规则折叠后的形态（14 位 `VC-2026-000001`
  → `VC-*001`，保留首尾各 3 字符）。
- `devInfo.prodId`：产品标识，明文。
- `devInfo.protType=1`：Wi-Fi 单模；`discType=100`：官方写死的发现能力位图。
- `services`：设备声明的物模型服务（switch 官方样例占位 + `cust.detection`
  「有人经过」事件服务 + `cust.unpair` 解除配对命令服务，后两者契约见
  `docs/events/` 与 `docs/commands/`）。
- 设备对组播请求会按官方的盲发重传机制多发几份，工具已按（应答方+报文ID+负载）
  去重，多次应答只显示一条。

校验用法（给自动化用）：`--expect-sn <完整序列号>`、`--expect-prod-id <产品标识>`
校验应答内容，符合返回 0，否则返回 1；`--timeout` 改等待秒数。

## 四、一条命令自检

```bash
bash device/linux/virtual_camera/tools/check_discovery.sh
```

自动完成：配置并构建 → 起一个虚拟摄像头实例（临时数据目录，默认身份
`VC-2026-000001`/`00414`）→ 等服务就绪 → 发官方发现请求 → 校验应答里的
sn 与 prodId 与启动配置一致 → 校验取图接口的应答 → 停止实例。可用环境变量 `SN`、
`PROD_ID`、`BUILD_DIR` 覆盖默认值。全绿时最后打印「自检通过」。

需要 `VC_SDK_SRC` 指向 `communication_iot_connect` 的共享克隆（见第一节）。

## 五、目录结构

```
device/linux/virtual_camera/
├── CMakeLists.txt        # 构建入口：第三方依赖 + SDK 副本 + 补丁 + 程序
├── cmake/
│   ├── prepare_sdk.sh    # 复制上游源码树→归一化 LF→按序套补丁（构建时执行）
│   └── vc_mbedtls_config.h  # mbedtls 配置：默认配置 + 打开 SDK 需要的 CCM
├── patches/              # 对上游 SDK 的全部改动（含 README 说明）
├── src/virtual_camera_main.c  # 程序本体：照官方样例初始化 SDK 的小启动器
├── src/snapshot_server.c # 取图接口（HTTP，TCP 8080）：约定在设备侧的参考实现
├── src/snapshot.jpg      # 取图接口返回的抓拍图（固定图片）；snapshot_image.c.in 是它在构建时转成 C 数组的模板
└── tools/
    ├── discover.py       # 官方发现请求工具（控制端行为的独立实现）
    ├── check_discovery.sh # 一条命令自检（发现链路、取图接口）
    ├── check_snapshot.py # 校验取图接口的应答，可以对着任何运行中的设备用
    ├── make_snapshot.py  # 重新生成 src/snapshot.jpg（需要 Pillow）
    ├── lan_relay.py      # 局域网中转（Windows 侧）：热点网卡上控制中枢 ↔ 虚拟摄像头的 UDP 报文和取图的 TCP 连接，见第七节
    ├── vc_bridge.py      # 桥（WSL 侧）：中转 ↔ 本机虚拟摄像头，见第七节
    ├── relay_frames.py   # 上面两个脚本共用的约定：端口与帧头
    ├── tcp_forward.py    # 上面两个脚本共用的 TCP 转接（取图通道经过它们的方式）
    ├── onboard-peer.sh   # 上板联调时 WSL 一侧的对端：虚拟摄像头 + 桥（带触发「有人经过」的通道）
    └── relay_rehearsal.sh # 中转链路的电脑侧预演（不需要控制中枢），见第七节
```

## 六、WSL 的网络形态（跨机器联调的已知限制）

- **NAT 模式**（WSL 默认）：组播出不了 WSL，本页的发现验证只能在 WSL 内部
  （两个进程之间）做。
- **镜像模式**（`.wslconfig` 里 `networkingMode=mirrored`，2026-12-05 起本机启用）：
  只有 Windows「网络列表」里登记过的网卡才会被镜像进 WSL。本机的电脑热点网卡
  （控制中枢所连的 192.168.137.1，`WLAN 6`）不在其中——`Get-NetConnectionProfile`
  只列出公司 Wi-Fi——所以控制中枢发来的组播请求仍然进不了 WSL。
  这不是网络位置感知服务（NlaSvc）没启动造成的：2026-12-05 用管理员权限把它启动
  之后，系统日志里这块网卡的连通性已被判定为「本地」，网络列表里仍然没有它，
  WSL 里对应的那块网卡也仍是关闭状态。观察到 `WLAN 6` 与公司 Wi-Fi 用的 `WLAN 2`
  共用同一个设备 ID，在网卡的驱动注册表里没有自己的条目（它是无线网卡驱动为
  热点另开的一块端口）；推测网络列表因此不把它当作独立网卡，这一点没有进一步
  验证。要走直连，得换一种接法，让电脑上有一块被正常登记的网卡与控制中枢同处一个
  网段（例如两者都接路由器）；哪种接法可行尚未验证。
  镜像模式下 WSL 里的地址与 Windows 一致（本机为 7.249.247.152），不再是 NAT
  时的 172.17.x.x。

所以与控制中枢联调时，用第七节的「局域网中转」把报文送进 WSL；或者把虚拟摄像头挪到
开发局域网里的另一台 Linux 机器直接跑（本文的构建与运行步骤不变）。

另外，同一 WSL 主机里两个实例监听同一个 UDP 5683 端口（SO_REUSEADDR），发现
（组播）两个都能应答；但发往该主机 5683 的**单播**报文只会有一个实例收到，
配对（04）如需双实例同主机测试，要借助不同网络命名空间或分主机。
控制端（协议核心/CLI）与虚拟摄像头同机时同理：控制端订阅事件后自己监听本机
  5683，会把发往该端口的单播截胡——订阅之后再发起的配对（SPEKE POST 打在 5683）
  会收到自己应答的 4.04、设备根本收不到。重配对前必须先 `UnsubscribeEvent()` 停掉
  监听（控制中枢与摄像头异机部署时没有这种遮挡；协议核心的 e2e 已按此顺序，见
  `controller/core/docs/api.md` 能力三）。

镜像模式还有两点会影响同机部署时的地址选择（2026-12-05 实测）：WSL 里发往
`127.0.0.1` 的报文会被路由到 Windows（系统为共享回环加了一条 `127.0.0.1 via … dev
loopback0 table 127` 的路由），WSL 里的进程绑了通配地址也收不到，`127.0.0.2` 等其他
回环地址才留在 WSL 内部；同一端口上，绑定具体地址的 socket 优先于绑定通配地址的
socket 收单播（组播仍归加入了组的 socket）。

另外，虚拟摄像头启动时绑定「第一个非回环的 IPv4 地址」所在的网卡（补丁 0030）；
镜像进来的网卡多于一块时绑哪块取决于枚举顺序，目前不能指定。

## 七、与控制中枢联调：局域网中转

WSL 的镜像网络不覆盖热点网卡时（第六节），用两个小脚本把控制中枢与虚拟摄像头之间的
UDP 报文接力转发，报文内容原样转发、不解析、不改动。中转覆盖控制中枢访问设备的全部往来，也转发取图的 TCP 连接（见本节末尾）：

| 控制中枢 → 设备（电脑热点地址 192.168.137.1） | 用途 | 设备 → 控制中枢 |
| --- | --- | --- |
| 组播 `238.100.0.0:5683` | 发现（每轮扫描都发） | 单播应答，带类型与序列号 |
| 组播 `238.101.0.0:5686` | 本地控制的发现（设备配对后才应答，应答带凭据标识，建会话前核对凭据要用） | 单播应答 |
| 单播 `:5683` | 配对（PIN 协商、交付凭据） | 单播应答 |
| 单播 `:5686` | 会话、指令 | 单播应答 |
| TCP `:8080` | 取图 | 抓拍图 |
| （没有对应的请求） | 设备主动的上报：「有人经过」、指令回读，发往控制中枢的 5683 | 控制中枢给上报的确认 |

```
控制中枢 <──组播应答、配对应答──── [电脑热点网卡 192.168.137.1:5683] ─┐
控制中枢 <──会话与指令的应答────── [电脑热点网卡 192.168.137.1:5686] ─┤ tools/lan_relay.py（Windows）
控制中枢 ──控制中枢对上报的确认──────>                              ─┘   │ 回环 127.0.0.1:15683
控制中枢 <──设备主动的上报── tools/vc_bridge.py（WSL）<──────────────────┘
                        └── 虚拟摄像头（本机，地址按 127.0.0.3 访问）
```

控制中枢看到的是：设备就在电脑的热点地址上（本机 192.168.137.1），与局域网上真实设备的
表现一样。

步骤：

1. `.wslconfig`：`[wsl2]` 段 `networkingMode=mirrored`，`[experimental]` 段
   `ignoredPorts=5683,5686`——镜像模式下 Windows 与 WSL 默认不能同时监听同一个端口，
   而中转和虚拟摄像头都要用 UDP 5683 与 5686。改后执行 `wsl --shutdown`（会中断
   WSL 里正在运行的其他任务，先协调）。
2. Windows：`python device/linux/virtual_camera/tools/lan_relay.py 192.168.137.1 --verbose`
   （参数是热点网卡上的本机地址）。
3. WSL：`bash device/linux/virtual_camera/tools/onboard-peer.sh`——启动虚拟摄像头和桥，并准备好
   触发通道：`echo person > /tmp/oneconnect-onboard.in` 让虚拟摄像头上报一次
   「有人经过」。虚拟摄像头的配对状态保存在 `build/onboard-peer/data`；删掉这个目录
   再启动，它就回到未配对状态。也可以按第二节单独启动虚拟摄像头，再运行
   `python3 device/linux/virtual_camera/tools/vc_bridge.py --verbose`。
4. 控制中枢上打开应用。设备被发现后地址显示为 192.168.137.1，配对、在线状态、
   「有人经过」提醒、实时画面页的抓拍图、移除都经这条链路进行。

上板之前，可以先在电脑上把这条链路完整预演一遍（不需要控制中枢；用两个网络命名空间
扮演控制中枢和电脑，对端是真实的虚拟摄像头进程，检查项覆盖发现、配对、建会话、指令
回读、有人经过、取图、解除配对、重启后回到未配对）：

```bash
wsl -d Ubuntu-22.04 -u root -- bash device/linux/virtual_camera/tools/relay_rehearsal.sh
```

注意：

- 取图的 TCP 连接也要经过桥：`lan_relay.py` 在热点地址的 8080 端口上接受连接，转给
  `vc_bridge.py` 的 15680 端口（`--snapshot-upstream`、`--snapshot-port`），桥再转给虚拟
  摄像头的取图接口（`127.0.0.3:8080`）；两段转接共用 `tcp_forward.py`。要绕这一下，是
  因为镜像模式下 WSL 里绑定在 `127.0.0.1` 或 `0.0.0.0` 上的监听会同时占住 Windows 一侧
  的同一个端口（2026-12-06 实测：虚拟摄像头监听 `127.0.0.1:8080` 时，Windows 上绑定
  `192.168.137.1:8080` 报 10013）。列进 `ignoredPorts` 的端口才不受此限，5683 与 5686
  因此进了名单。绑定在 `127.0.0.3` 上的监听不占 Windows 的端口，Windows 也连不到它，
  所以这一跳用另一个端口。8080 不需要加进 `ignoredPorts`，不用再改 `.wslconfig`。
- 两个脚本之间的那一跳用 15683 端口。列进 `ignoredPorts` 的端口不再经回环在
  Windows 与 WSL 之间转发，所以这一跳不能用 5683 或 5686。
- 桥的地址约定（镜像模式下实测，见第六节）：桥的 socket 绑定 `127.0.0.2`，虚拟
  摄像头会把会话报文的源地址记作「控制端地址」，之后把上报发往 `127.0.0.2:5683`，
  由桥接住再送回控制中枢；桥发给虚拟摄像头时用 `127.0.0.3`，因为 WSL 里发往
  `127.0.0.1` 的报文会被路由到 Windows。控制中枢对上报的确认从桥的 `127.0.0.2:5683`
  发回虚拟摄像头，它看到的对端才与发出上报时一致。
- 同一 WSL 里如果还有别的虚拟摄像头实例在跑，它也会应答组播请求，控制中枢会把它一并列
  出；而发往虚拟摄像头的单播报文会被哪个实例接到并不确定。联调前先确认
  WSL 里只有自己这一个实例。
- 这条链路是在镜像模式下验证的；NAT 模式下没有验证过。
