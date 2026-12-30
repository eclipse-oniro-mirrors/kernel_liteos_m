#!/bin/bash
# 中转链路的电脑侧预演（在 WSL 里以 root 运行）：不用控制中枢，验证 lan_relay.py 与
# vc_bridge.py 这条链路能承载控制中枢访问设备的全部往来——发现、配对、建会话、
# 指令回读、设备主动上报、「有人经过」、解除配对，以及取图通道（TCP 8080）。
#
#   wsl -d <发行版> -u root -- bash device/linux/virtual_camera/tools/relay_rehearsal.sh
#
# 做法是用两个网络命名空间分别扮演「控制中枢」和「电脑（热点网卡）」，地址关系与上板时
# 一致；在「控制中枢」一侧跑的是协议核心的控制端 CLI（controller_cli），对端是真实的
# 虚拟摄像头进程：
#
#   [ns controller 10.98.0.2] controller_cli ──veth──► [ns pc 10.98.0.1] lan_relay.py
#        ◄── 设备应答 / 设备上报 ──                 │ veth（10.99.0.2 → 10.99.0.1）
#   [根命名空间] vc_bridge.py（127.0.0.2）◄────────┘      └──► 虚拟摄像头（127.0.0.3）
#
# 前置：构建过协议核心与虚拟摄像头（在 controller/core/ 目录执行 bash build.sh --e2e）。
# 全部通过时最后打印「预演通过」，退出码 0；任何一步不符都打印「预演失败」并以非零退出。
set -u
# 本脚本在组件的 device/linux/virtual_camera/tools/ 下，向上四层是 oneconnect/ 目录
ONECONNECT_ROOT="$(cd "$(dirname "$0")/../../../.." && pwd)"
CLI="$ONECONNECT_ROOT/controller/core/build/pc/controller_cli"
VC="$ONECONNECT_ROOT/build/virtual_camera/virtual_camera"
TOOLS="$ONECONNECT_ROOT/device/linux/virtual_camera/tools"
WORK="$ONECONNECT_ROOT/build/relay-rehearsal"
SN=VC-P07-900901
NS_CONTROLLER=oc-relay-controller
NS_PC=oc-relay-pc
FAILED=0

check() { # check <说明> <条件命令...>
  local what="$1"
  shift
  if "$@"; then
    echo "  通过：$what"
  else
    echo "  失败：$what"
    FAILED=1
  fi
}

cleanup() {
  [ -n "${VC_PID:-}" ] && kill "$VC_PID" 2>/dev/null
  [ -n "${BRIDGE_PID:-}" ] && kill "$BRIDGE_PID" 2>/dev/null
  for ns in "$NS_CONTROLLER" "$NS_PC"; do
    ip netns pids "$ns" 2>/dev/null | xargs -r kill 2>/dev/null
  done
  sleep 0.5
  ip netns del "$NS_CONTROLLER" 2>/dev/null
  ip netns del "$NS_PC" 2>/dev/null
  ip link del veth-relay-host 2>/dev/null
  ip link del veth-relay-pc2 2>/dev/null
  rm -f "/tmp/oneconnect-rehearsal-in.$$"
}
trap cleanup EXIT

if [ "$(id -u)" != "0" ]; then
  echo "需要 root（创建网络命名空间）：wsl -d <发行版> -u root -- bash $0" >&2
  exit 2
fi
for f in "$CLI" "$VC"; do
  [ -x "$f" ] || { echo "缺少 $f：先在 oneconnect_core 下执行 bash build.sh" >&2; exit 2; }
done
rm -rf "$WORK"
mkdir -p "$WORK"

# 两个命名空间。地址在链路 up 之后再配，并显式给出广播地址：链路 down 时配地址，
# 内核会把广播地址记成本机地址，libcoap 就把发往它的请求当成组播、拒绝可确认报文。
ip netns add "$NS_CONTROLLER"
ip netns add "$NS_PC"
ip link add veth-relay-host type veth peer name veth-relay-pc
ip link add veth-relay-pc2 type veth peer name veth-relay-ctl
ip link set veth-relay-pc netns "$NS_PC"
ip link set veth-relay-pc2 netns "$NS_PC"
ip link set veth-relay-ctl netns "$NS_CONTROLLER"
ip link set veth-relay-host up
ip addr add 10.99.0.1/24 brd + dev veth-relay-host
for ns in "$NS_CONTROLLER" "$NS_PC"; do ip netns exec "$ns" ip link set lo up; done
ip netns exec "$NS_PC" ip link set veth-relay-pc up
ip netns exec "$NS_PC" ip addr add 10.99.0.2/24 brd + dev veth-relay-pc
ip netns exec "$NS_PC" ip link set veth-relay-pc2 up
ip netns exec "$NS_PC" ip addr add 10.98.0.1/24 brd + dev veth-relay-pc2
ip netns exec "$NS_CONTROLLER" ip link set veth-relay-ctl up
ip netns exec "$NS_CONTROLLER" ip addr add 10.98.0.2/24 brd + dev veth-relay-ctl
ip netns exec "$NS_CONTROLLER" ip route add default via 10.98.0.1
ip netns exec "$NS_PC" ip route add default via 10.99.0.1

# 触发命令的管道放在 /tmp（D 盘的挂载不支持命名管道）；以读写方式打开，读端才不会
# 因为还没有人写入而看到文件结束。
FIFO="/tmp/oneconnect-rehearsal-in.$$"
mkfifo "$FIFO" || exit 2
exec 3<> "$FIFO"
"$VC" --sn $SN --data-dir "$WORK/vc/data" --log-level 5 <&3 > "$WORK/vc.log" 2>&1 &
VC_PID=$!
python3 "$TOOLS/vc_bridge.py" --verbose > "$WORK/bridge.log" 2>&1 &
BRIDGE_PID=$!
ip netns exec "$NS_PC" python3 "$TOOLS/lan_relay.py" 10.98.0.1 --camera 10.99.0.1:15683 \
  --snapshot-upstream 10.99.0.1:15680 --verbose > "$WORK/relay.log" 2>&1 &
sleep 8

# controller <controller_cli 的参数…>：在「控制中枢」一侧运行控制端，输出留在 $WORK/ 里
controller() {
  local name="$1"
  shift
  ip netns exec "$NS_CONTROLLER" "$CLI" --kv-root "$WORK/kv-controller" "$@" > "$WORK/$name.txt" 2>&1
  grep -E "VC-CLI" "$WORK/$name.txt" | cut -c1-200
}
# has <模式> <日志文件名>：日志文件是否含有该内容
has() { grep -q "$1" "$WORK/$2"; }

echo "== 1. 发现（经中转）"
controller scan1 --action scan --timeout 30
check "扫描发现了虚拟摄像头，地址是中转所在地址" has "sn=VC-\*901 .*baseUrl=10.98.0.1" scan1.txt
UDID=$(sed -n 's/^VC-CLI scan udid=\([^ ]*\) sn=.*/\1/p' "$WORK/scan1.txt" | head -1)
[ -n "$UDID" ] || { echo "预演失败：没有发现设备，日志见 $WORK"; exit 1; }

echo "== 2. 配对"
controller pair --action pair --sn $SN --cred-out "$WORK/cred" --timeout 60
check "配对成功" has "VC-CLI pair ok" pair.txt

echo "== 3. 建会话、订阅、发指令（读全部服务的状态）、等设备上报"
controller watch --action watch --udid "$UDID" --cred-in "$WORK/cred" --timeout 20 &
WATCH_PID=$!
# watch 先扫描再建会话；等指令的回读上报到了，会话才活跃，这时再触发「有人经过」
n=0
until has "VC-CLI event" watch.txt || [ $n -ge 60 ]; do n=$((n+1)); sleep 0.5; done
echo person >&3
sleep 2
echo person >&3
wait $WATCH_PID
grep -E "VC-CLI event" "$WORK/watch.txt" | cut -c1-200
check "指令的回读上报到达了控制中枢一侧" has 'VC-CLI event.*"sid":"switch"' watch.txt
check "「有人经过」上报到达了控制中枢一侧" has "VC-CLI event.*cust.personPassed" watch.txt

echo "== 4. 取图（经中转的 TCP 连接）：不带令牌被拒绝，带令牌取到画面"
# 令牌按约定（docs/contracts/snapshot-image.md 第 4 节）在这里用另一种方式算一遍：密钥是
# 控制端保存的 authCode 字符串。设备一侧用它自己保存的配对凭据算，两边一致才放行。
AUTH_CODE=$(sed -n 's/^authCode=//p' "$WORK/cred")
TOKEN=$(python3 -c 'import hashlib,hmac,sys;print(hmac.new(sys.argv[1].encode(),b"oneconnect-media-token-v1",hashlib.sha256).hexdigest())' "$AUTH_CODE")
ip netns exec "$NS_CONTROLLER" python3 "$TOOLS/check_snapshot.py" --host 10.98.0.1 --token "$TOKEN" \
  > "$WORK/snapshot.txt" 2>&1
cat "$WORK/snapshot.txt"
check "控制中枢一侧经中转取到了抓拍图，不带令牌的请求被拒绝" has "取图接口符合约定" snapshot.txt

echo "== 5. 解除配对：设备确认并恢复出厂（虚拟摄像头以退出模拟重启）"
controller unpair --action unpair --udid "$UDID" --cred-in "$WORK/cred" --timeout 60
check "解除配对命令已受理" has "VC-CLI unpair ok" unpair.txt
n=0
while kill -0 $VC_PID 2>/dev/null && [ $n -lt 20 ]; do n=$((n+1)); sleep 0.5; done
check "虚拟摄像头已退出（模拟重启）" sh -c "! kill -0 $VC_PID 2>/dev/null"
check "设备侧恢复出厂返回 0" has "unpair restore ret 0" vc.log

echo "== 6. 重启后的设备回到未配对状态（另一台控制端看得到空的设备标识）"
"$VC" --sn $SN --data-dir "$WORK/vc/data" --log-level 5 <&3 > "$WORK/vc-restart.log" 2>&1 &
VC_PID=$!
sleep 8
ip netns exec "$NS_CONTROLLER" "$CLI" --kv-root "$WORK/kv-stranger" --action scan --timeout 30 \
  > "$WORK/scan-after.txt" 2>&1
grep -E "VC-CLI scan udid=.* sn=" "$WORK/scan-after.txt" | cut -c1-200
check "应答里的设备标识为空（未配对）" has "sn=VC-\*901 devId= prodId=" scan-after.txt

if [ "$FAILED" = "0" ]; then
  echo "预演通过（日志在 $WORK）"
else
  echo "预演失败（日志在 $WORK）"
  exit 1
fi
