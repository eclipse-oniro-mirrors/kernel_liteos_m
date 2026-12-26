#!/bin/sh
# 用一份指定的配置目录启动上游 OpenDesk 的 HTTP 服务，确认它能报告就绪，然后结束。
# 用途：验证某个 setting.json（例如应用内置的默认配置）能被上游正常加载。
# 用法：check_cfg.sh <配置目录>   例：check_cfg.sh /data/local/tmp/hub/cfg-min
HUB=${HUB:-/data/local/tmp/hub}
CFG=$1
PORT=${HUB_PORT:-4096}
cd "$HUB" || exit 1
export GLIBC_TUNABLES=glibc.pthread.rseq=0
export LD_LIBRARY_PATH="$HUB/rt"
export HOME="$HUB"
export TMPDIR="$HUB/tmp"
export OPENDESK_BUILTIN_PLUGINS_DIRECTORY="$HUB/plugins"
mkdir -p "$TMPDIR"
LOG="$HUB/serve-check.log"
"$HUB/rt/ld-linux-aarch64.so.1" --library-path "$HUB/rt" "$HUB/rt/node" "$HUB/cli/opendesk" serve \
  --hostname 127.0.0.1 --port "$PORT" --config-directory "$CFG" > "$LOG" 2>&1 &
PID=$!
i=0
while [ $i -lt 40 ]; do
  OUT=$("$HUB/rt/ld-linux-aarch64.so.1" --library-path "$HUB/rt" "$HUB/rt/node" -e "fetch('http://127.0.0.1:$PORT/global/health').then(function(r){return r.text()}).then(function(t){console.log('HEALTH '+t)}).catch(function(e){console.log('WAIT '+e.message)})" 2>&1)
  case "$OUT" in
    *HEALTH*) echo "$OUT"; break ;;
  esac
  if ! kill -0 $PID 2>/dev/null; then echo "服务进程已退出"; break; fi
  sleep 1
  i=$((i + 1))
done
[ $i -ge 40 ] && echo "等待 40 秒仍未就绪"
kill $PID 2>/dev/null
echo "--- 服务日志末尾"
tail -n 6 "$LOG"
