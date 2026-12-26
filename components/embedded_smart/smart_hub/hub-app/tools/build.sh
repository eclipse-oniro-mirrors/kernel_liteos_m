#!/bin/bash
# 家庭中枢应用的构建脚本：安装依赖 → 构建 → 签名 → 安装。
#
# 用法：
#   tools/build.sh                    构建并安装到已连接的设备
#   SKIP_INSTALL=1 tools/build.sh     只构建和签名
#   START=1 tools/build.sh            安装后启动应用
#
# 在 Git Bash 中运行。用到的工具由下面的环境变量定位，不设置时取默认值；默认值对应 Windows 上的标准安装位置，
# 安装位置不同时必须设置（为了不必每次输入，可以写进 ~/.bashrc）：
#   DEVECO      DevEco Studio 安装目录（默认 C:\Program Files\Huawei\DevEco Studio）
#               例如：DEVECO="/d/Tools/DevEco Studio" tools/build.sh
#   SDK_DIR     OpenHarmony SDK 根目录，其下有以版本号命名的子目录（默认 %LOCALAPPDATA%\OpenHarmony\Sdk，
#               即 DevEco Studio 下载 SDK 的位置）
#   SDK_VERSION 上述子目录的名字（默认 23）
#   HDC         hdc 可执行文件（默认依次找：PATH 里的 hdc、SDK 的 toolchains 目录下的 hdc）
#   HDC_TARGET  设备连接键（hdc list targets 列出的那一列）
#   DEVICE_UDID 允许安装的设备标识（仅 SIGN_MODE=debug 用），不指定时自动读取已连接设备的标识
#   SIGN_MODE   签名身份，见下文“签名身份”一节，默认 system
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUNDLE_NAME=com.aihome.hub
ABILITY_NAME=EntryAbility
SDK_VERSION="${SDK_VERSION:-23}"
SIGN_MODE="${SIGN_MODE:-system}"

DEVECO="${DEVECO:-/c/Program Files/Huawei/DevEco Studio}"
SDK_DIR="${SDK_DIR:-/c/Users/$USERNAME/AppData/Local/OpenHarmony/Sdk}"
SDK_LIB="$SDK_DIR/$SDK_VERSION/toolchains/lib"
# hdc 随 SDK 安装在 toolchains 目录下；它既不在 PATH 里也不在这个目录时，用环境变量 HDC 指定
HDC="${HDC:-$(command -v hdc || echo "$SDK_DIR/$SDK_VERSION/toolchains/hdc.exe")}"

if [ ! -d "$DEVECO/tools" ]; then
  echo "找不到 DevEco Studio：$DEVECO" >&2
  echo "它没有安装在默认位置时，用环境变量 DEVECO 指定安装目录，例如：DEVECO=\"/d/Tools/DevEco Studio\" $0" >&2
  exit 1
fi
if [ ! -d "$SDK_DIR/$SDK_VERSION" ]; then
  echo "找不到 OpenHarmony SDK：$SDK_DIR/$SDK_VERSION" >&2
  echo "SDK 在别的位置时，用环境变量 SDK_DIR 指定 SDK 根目录（其下有以版本号命名的子目录），必要时用 SDK_VERSION 指定这个目录名" >&2
  exit 1
fi
if [ ! -x "$HDC" ] && ! command -v "$HDC" >/dev/null 2>&1; then
  echo "找不到 hdc：$HDC" >&2
  echo "用环境变量 HDC 指定 hdc 可执行文件（在 SDK 的 toolchains 目录下），或者把它所在的目录加入 PATH" >&2
  exit 1
fi

RUNTIME_ZIP="$PROJECT_DIR/entry/src/main/resources/rawfile/agent-runtime.zip"
UNSIGNED_HAP="$PROJECT_DIR/entry/build/default/outputs/default/entry-default-unsigned.hap"
SIGNED_HAP="$PROJECT_DIR/out/hub-app-signed.hap"
APP_CERT="$PROJECT_DIR/signing/app-cert-chain.pem"
GENERATED="$PROJECT_DIR/signing/generated"

# 签名身份。两种身份都只用 OpenHarmony SDK 自带的公开签名材料（别名和口令是 SDK 公开的默认值）。
#   system  系统应用身份。系统对这类应用执行的系统调用限制更宽，Agent 依赖的 Node 才能在应用内启动。
#           仅适用于信任 OpenHarmony 公开测试证书的开发板。
#   debug   普通应用身份（调试签名），只能安装到签名描述文件中列出的设备上。
#           在开发板上，这种身份下 Agent 进程启动后会被系统终止（见 README 的“已知限制”）。
if [ "$SIGN_MODE" = "system" ]; then
  PROFILE_TEMPLATE="$PROJECT_DIR/signing/profile.system.template.json"
  KEY_ALIAS_PROFILE="openharmony application profile release"
  PROFILE_CERT="$SDK_LIB/OpenHarmonyProfileRelease.pem"
elif [ "$SIGN_MODE" = "debug" ]; then
  PROFILE_TEMPLATE="$PROJECT_DIR/signing/profile.debug.template.json"
  KEY_ALIAS_PROFILE="openharmony application profile debug"
  PROFILE_CERT="$SDK_LIB/OpenHarmonyProfileDebug.pem"
else
  echo "SIGN_MODE 只能是 system 或 debug，当前为：$SIGN_MODE" >&2
  exit 1
fi
PROFILE_JSON="$GENERATED/hub-$SIGN_MODE-profile.json"
PROFILE_P7B="$GENERATED/hub-$SIGN_MODE-profile.p7b"

KEYSTORE="$SDK_LIB/OpenHarmony.p12"
KEY_ALIAS_APP="openharmony application release"
KEY_PASSWORD=123456

HVIGORW="$DEVECO/tools/hvigor/bin/hvigorw.bat"
OHPM="$DEVECO/tools/ohpm/bin/ohpm.bat"
JAVA="$DEVECO/jbr/bin/java.exe"
NODE="$DEVECO/tools/node/node.exe"
DEVECO_SDK_CLANG="$SDK_DIR/$SDK_VERSION/native/llvm/bin/clang.exe"

for required in "$HVIGORW" "$OHPM" "$JAVA" "$NODE" "$DEVECO_SDK_CLANG" "$KEYSTORE" "$SDK_LIB/hap-sign-tool.jar" \
  "$PROFILE_CERT" "$APP_CERT" "$PROFILE_TEMPLATE" "$RUNTIME_ZIP"; do
  if [ ! -f "$required" ]; then
    echo "缺少文件：$required" >&2
    if [ "$required" = "$RUNTIME_ZIP" ]; then
      echo "运行时压缩包需要先生成，方法见 README.md 的“构建”一节" >&2
    fi
    exit 1
  fi
done

HDC_ARGS=()
if [ -n "${HDC_TARGET:-}" ]; then
  HDC_ARGS=(-t "$HDC_TARGET")
fi
# hdc 只认 Windows 写法的本地路径
to_windows_path() {
  if command -v cygpath >/dev/null 2>&1; then
    cygpath -w "$1"
  else
    echo "$1"
  fi
}

# hvigor 需要的环境：自带的 Node 和 Java，以及 SDK 位置
export NODE_HOME="$DEVECO/tools/node"
export JAVA_HOME="$(to_windows_path "$DEVECO/jbr")"
export DEVECO_SDK_HOME="$(to_windows_path "$SDK_DIR")"
# 打包步骤会直接调用 java，需要能从 PATH 里找到
export PATH="$DEVECO/jbr/bin:$PATH"

cd "$PROJECT_DIR"
if [ ! -f local.properties ]; then
  echo "sdk.dir=$(to_windows_path "$SDK_DIR")" > local.properties
  echo "已生成 local.properties（指向 $SDK_DIR）"
fi

# 编译系统调用垫片（不链接任何函数库），放在 rawfile 目录里随安装包发布
echo "==> 编译系统调用垫片"
SHIM_OUTPUT="$PROJECT_DIR/entry/src/main/resources/rawfile/libsyscall_shim.so"
"$DEVECO_SDK_CLANG" --target=aarch64-linux-ohos -O2 -shared -fPIC -nostdlib \
  -o "$SHIM_OUTPUT" "$PROJECT_DIR/tools/syscall_shim.c"

# 安装工程内声明的依赖（目前只有原生库的类型声明），对应 DevEco Studio 里的“同步”操作
echo "==> 安装依赖"
"$OHPM" install --all

echo "==> 构建"
"$HVIGORW" --mode module -p product=default -p module=entry@default -p buildMode=release assembleHap --no-daemon

echo "==> 签名（身份：$SIGN_MODE）"
mkdir -p "$GENERATED" "$PROJECT_DIR/out"

# 设备标识：优先取环境变量，否则向已连接的设备查询。系统应用身份的签名描述文件不需要设备标识
DEVICE_UDID="${DEVICE_UDID:-}"
if [ "$SIGN_MODE" = "debug" ]; then
  if [ -z "$DEVICE_UDID" ] && [ -x "$HDC" ]; then
    DEVICE_UDID="$("$HDC" ${HDC_ARGS[@]+"${HDC_ARGS[@]}"} shell "bm get -u" 2>/dev/null | tr -d '\r' \
      | grep -E '^[0-9A-Za-z]{64}$' | head -n 1)"
  fi
  if [ -z "$DEVICE_UDID" ]; then
    echo "无法确定设备标识：请连接设备，或用 DEVICE_UDID=<设备标识> 指定" >&2
    exit 1
  fi
fi

# 填写签名描述文件模板：新的唯一编号、应用证书（证书链中的第一张，即应用自身的证书）、允许安装的设备
"$NODE" -e '
const fs = require("fs");
const crypto = require("crypto");
const template = JSON.parse(fs.readFileSync(process.argv[1], "utf8"));
const pem = fs.readFileSync(process.argv[2], "utf8").replace(/\r\n/g, "\n");
const leaf = pem.match(/-----BEGIN CERTIFICATE-----\n[\s\S]*?-----END CERTIFICATE-----\n/);
if (!leaf) {
  throw new Error("证书文件里没有找到证书：" + process.argv[2]);
}
template.uuid = crypto.randomUUID();
const info = template["bundle-info"];
if ("development-certificate" in info) {
  info["development-certificate"] = leaf[0];
}
if ("distribution-certificate" in info) {
  info["distribution-certificate"] = leaf[0];
}
if (template["debug-info"]) {
  template["debug-info"]["device-ids"] = [process.argv[4]];
}
fs.writeFileSync(process.argv[3], JSON.stringify(template, null, 2) + "\n");
' "$PROFILE_TEMPLATE" "$APP_CERT" "$PROFILE_JSON" "$DEVICE_UDID"

"$JAVA" -jar "$SDK_LIB/hap-sign-tool.jar" sign-profile -mode localSign \
  -keyAlias "$KEY_ALIAS_PROFILE" -keyPwd "$KEY_PASSWORD" \
  -profileCertFile "$PROFILE_CERT" \
  -inFile "$PROFILE_JSON" -keystoreFile "$KEYSTORE" -keystorePwd "$KEY_PASSWORD" \
  -outFile "$PROFILE_P7B" -signAlg SHA256withECDSA

"$JAVA" -jar "$SDK_LIB/hap-sign-tool.jar" sign-app -mode localSign \
  -keyAlias "$KEY_ALIAS_APP" -keyPwd "$KEY_PASSWORD" \
  -appCertFile "$APP_CERT" -profileFile "$PROFILE_P7B" \
  -inFile "$UNSIGNED_HAP" -signAlg SHA256withECDSA \
  -keystoreFile "$KEYSTORE" -keystorePwd "$KEY_PASSWORD" \
  -outFile "$SIGNED_HAP"
echo "安装包：$SIGNED_HAP（$(du -h "$SIGNED_HAP" | cut -f1)）"

if [ "${SKIP_INSTALL:-0}" = "1" ]; then
  echo "SKIP_INSTALL=1：跳过安装"
  exit 0
fi

echo "==> 安装"
"$HDC" ${HDC_ARGS[@]+"${HDC_ARGS[@]}"} install -r "$(to_windows_path "$SIGNED_HAP")"

if [ "${START:-0}" = "1" ]; then
  echo "==> 启动"
  MSYS_NO_PATHCONV=1 "$HDC" ${HDC_ARGS[@]+"${HDC_ARGS[@]}"} shell "aa start -b $BUNDLE_NAME -a $ABILITY_NAME"
fi
