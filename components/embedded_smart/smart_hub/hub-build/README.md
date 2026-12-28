# 运行时构建（hub-build）

为 Agent 准备运行时。Agent 是上游的 OpenDesk，代码不作修改；要让它在 OpenHarmony 设备上运行，需要把 Node.js、glibc 和它依赖的第三方库一起带到设备上。这里把它们备齐，并连同中枢服务（hub-core）的构建产物打成 hub-app 安装包里的 `agent-runtime.zip`。运行时不放入仓库，每台电脑用这里的脚本按固定的版本生成。

hub-build 在整体中的位置见上一级目录的 README。

## 生成运行时

在 `hub-build` 目录下运行：

```
python tools/build_runtime.py
```

需要 Node.js 22.19 或更高、npm、Python 3.8 或更高和 git。第一次运行依次完成下面六步，大约需要十分钟（取决于网速），大部分时间用在下载和安装上游 OpenDesk 的依赖上：

| 步骤 | 做的事 |
|---|---|
| 取件 | 下载 Node.js 和 glibc 的安装包，核对校验值 |
| rt | 从安装包里解出 `rt/`：Node.js 和 glibc 的程序库 |
| 依赖 | 按 `runtime-deps/package-lock.json` 为 linux/arm64 安装 OpenDesk 依赖的第三方库 |
| OpenDesk | 取来上游 OpenDesk 的一个固定版本，构建它的命令行程序和内置插件，放进运行时 |
| 中枢服务 | 构建 hub-core |
| 打包 | 生成 `agent-runtime.zip` 和版本文件 `agent-runtime.version` |

每个步骤做完后记下自己的输入，再次运行时，输入没有变化的步骤直接跳过。所以 hub-core 有更新之后再运行一次，只会重新构建中枢服务并重新打包，大约一分钟。

生成之后，到 `hub-app` 目录下运行 `tools/build.sh` 构建应用，方法见 hub-app 的 README。

可选的参数：

| 参数 | 作用 |
|---|---|
| `--opendesk-dir <目录>` | 电脑上已有一份构建过的上游 OpenDesk 仓库时直接使用它，不再下载和构建 |
| `--registry <地址>` | 安装依赖时使用的 npm 源；不指定时沿用 npm 自己的配置 |
| `--force` | 忽略各步骤的记录，每一步都重做 |

## 运行时包含什么

`agent-runtime.zip` 解压后约 490 MB，压缩后约 186 MB：

| 目录 | 内容 | 来源 |
|---|---|---|
| `rt/` | Node.js 和 glibc 的程序库，约 122 MB | Node.js v23.11.1 的 linux-arm64 官方包；Debian 12 的三个软件包 |
| `cli/opendesk` | 上游 OpenDesk 的命令行程序 | 上游仓库，按 `runtime.lock.json` 里固定的提交号构建 |
| `plugins/` | OpenDesk 的内置插件 | 同上 |
| `node_modules/` | OpenDesk 运行时依赖的第三方库，约 346 MB | `runtime-deps/package-lock.json`，版本与上游锁文件逐个一致 |
| `hub/` | 中枢服务的构建产物 | hub-core 的 `dist/` |

运行时包里没有模型的配置。应用的配置在第一次启动时生成，见 hub-app 的 README 的“配置”一节。

## 版本固定在哪里

- `runtime.lock.json`：Node.js、glibc 的安装包和上游 OpenDesk 的版本、下载地址和校验值。每个安装包可以写多个下载地址，按顺序尝试。所有地址都下不下来时，可以从别的网络下载后放进 `dl/` 目录，已经存在且校验值一致的文件不再下载。
- `runtime-deps/package-lock.json`：第三方库的版本。它是从上游 OpenDesk 的锁文件里裁剪出来的，只保留运行时需要的部分。

更换上游 OpenDesk 的版本、重新计算第三方库的方法，写在 `tools/build_runtime.py` 的开头。更换之后需要在设备上重新验证。

## 配置

- **npm 源**：上游 OpenDesk 的配置指定 `@bitclub.ai` 等几个范围的包只从 registry.npmjs.org 下载，其余的包可以用 `--registry` 指定别的源。电脑需要能访问 gitcode.com、registry.npmjs.org，以及 Node.js 和 glibc 的下载地址。
- **模型配置**：正式使用的运行时包不带模型配置。调试时想把一份可用的配置打进包里，可以单独运行 `tools/generate/assemble_zip.py` 并加上 `--config <setting.json>`。这样生成的包含有模型密钥，不要提交，也不要转发。

## 目录结构

```
hub-build/
├─ runtime.lock.json            运行时各部分的版本、下载地址和校验值
├─ runtime-deps/                第三方库的依赖清单（package.json 和锁文件）
├─ app-seccomp-blocked.json     在设备上测得的、应用进程不允许使用的系统调用编号
├─ tools/
│  ├─ build_runtime.py          生成运行时的入口
│  ├─ generate/                 生成运行时时用到的脚本
│  ├─ device/                   在设备上运行 Agent、排查设备问题时用的脚本
│  └─ inspect/                  查看和分析运行时的脚本
└─ tests/                       在电脑上运行的测试
```

`tools/` 下的脚本按用途分在三处，下面各节说明每个脚本什么时候会用到。

## 生成运行时用到的脚本

平时只需要运行 `tools/build_runtime.py`。它在运行过程中会调用 `tools/generate/` 下的两个脚本；另外两个脚本只在更换上游 OpenDesk 的版本时用到。

| 脚本 | 什么时候用到 |
|---|---|
| `tools/build_runtime.py` | 生成运行时的入口 |
| `tools/generate/assemble_zip.py` | 入口脚本的“打包”一步调用它：把运行时打成 `agent-runtime.zip` |
| `tools/generate/prune_tree.py` | 入口脚本调用它：给 `node_modules` 去掉其他平台的原生包、文档和测试文件 |
| `tools/generate/shrink_lock.js` | 更换上游版本时，从上游的锁文件里重新计算第三方库的依赖清单 |
| `tools/generate/scan_imports.js` | 更换上游版本时，解析上游构建出的程序，列出运行时会加载的第三方包，作为上一个脚本的输入。第一个参数是 acorn 所在目录的完整路径 |

## 在设备上调试 Agent 用的脚本

调试 Agent 时可以不经过应用，把 `runtime/` 目录的内容放到设备的 `/data/local/tmp/hub` 下直接运行。`tools/device/` 下的脚本假定运行时在这个目录下（用环境变量 `HUB` 可以改成别的位置），模型的配置在其中的 `cfg/setting.json`。

| 脚本 | 作用 |
|---|---|
| `run_cli.sh <输出文件> <参数...>` | 运行一次 OpenDesk 命令行，结束后报告耗时和峰值内存 |
| `serve.sh start\|stop\|status` | 在后台启动、停止 OpenDesk 的 HTTP 服务，或者查看状态；默认端口 4096，用环境变量 `HUB_PORT` 修改 |
| `serve_turns.js <服务地址> [轮数]` | 在电脑上运行：向设备上正在运行的服务连续发送几轮对话，统计每轮的耗时。使用前先把设备的端口转发到电脑：`hdc fport tcp:4096 tcp:4096` |
| `check_cfg.sh <配置目录>` | 用一份配置启动服务，确认它能报告就绪 |
| `net_check.js [网关地址[:端口]]` | 检查设备能否出网：域名解析、TCP 连接和 HTTPS 请求，不携带密钥 |
| `native_check.js <运行时目录>` | 逐个检查原生模块能否加载 |
| `trace_serve.sh` | 找出 Agent 在应用里运行时被系统拦下的系统调用，用法见下一节 |
| `make_seccomp_replica.py` | 生成 `trace_serve.sh` 需要的系统调用过滤程序，用法见下一节 |

## 排查应用内无法运行的问题

应用进程只能使用系统允许的系统调用，名单之外的调用会终止进程；在设备的调试终端里没有这个限制。所以会出现“调试终端里能运行，应用里运行不起来”。

`trace_serve.sh` 用来找出是哪些调用：它在同样的过滤规则下启动 OpenDesk 并完成一轮对话，列出被拦下的系统调用，以及发出这个调用的程序库。过滤规则由 `make_seccomp_replica.py` 生成：

1. 在 `hub-build` 目录下生成源码：`python tools/device/make_seccomp_replica.py app-seccomp-blocked.json seccomp_replica.c`
2. 用 OpenHarmony SDK 自带的编译器编译：`clang --target=aarch64-linux-ohos -O2 -o seccomp_replica seccomp_replica.c`
3. 把 `seccomp_replica` 放到设备的运行时目录下，在设备上运行 `trace_serve.sh`

`app-seccomp-blocked.json` 是在设备上逐个尝试测得的名单，与系统版本有关，更换设备后要重新测量。

## 查看和分析运行时用的脚本

`tools/inspect/` 下的脚本不参与生成过程，用来检查生成出来的运行时。

| 脚本 | 用途 |
|---|---|
| `list_zip.py <运行时包>` | 列出运行时包里有什么、各占多大 |
| `audit_tree.py <node_modules>` | 审计依赖目录：各平台的包、原生模块的架构、体积 |
| `deb_extract.py <deb> <输出目录>` | 解开 Debian 软件包，取出其中的文件 |
| `bundle_deps.py <程序>` | 从上游构建出的程序里找出它依赖的外部包 |
| `bundle_candidates.py <程序> <node_modules>` | 在上游构建出的程序里查找与第三方包名相同的字符串，用来核对依赖清单是否完整 |
| `ctx.py <文件> <前面字符数> <后面字符数> <条数> <正则表达式...>` | 在大文件里按正则表达式显示上下文 |

## 不入库的内容

仓库只收录脚本和依赖清单。下面这些由脚本生成，或者与本机有关，已经在 `.gitignore` 里排除：

| 路径 | 内容 |
|---|---|
| `dl/` | 下载的安装包和上游仓库的检出，约 2.2 GB |
| `runtime/` | 生成好的运行时 |
| `seccomp/` | 生成的系统调用过滤程序 |
| `cfg/` | OpenDesk 的配置，其中含有模型密钥 |
| `tmp-win32/` | 电脑上调试用的副本 |
| `sdk/` | 指向 OpenHarmony SDK 的链接 |

## 测试

在 `hub-build` 目录下运行：

```
python -m unittest discover -s tests
```
