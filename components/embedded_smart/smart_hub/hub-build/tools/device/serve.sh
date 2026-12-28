#!/bin/sh
# 板子上以后台常驻方式启动上游 OpenDesk 的 HTTP 服务（OpenCode 兼容接口，默认 127.0.0.1:4096）。
# 用法：serve.sh start|stop|status [额外的 serve 参数...]
HUB=${HUB:-/data/local/tmp/hub}
PIDFILE="$HUB/serve.pid"
LOG="$HUB/serve.log"
PORT=${HUB_PORT:-4096}

start() {
  if [ -f "$PIDFILE" ] && kill -0 "$(cat "$PIDFILE")" 2>/dev/null; then
    echo "已在运行 pid=$(cat "$PIDFILE")"
    return 0
  fi
  cd "$HUB" || return 1
  export GLIBC_TUNABLES=glibc.pthread.rseq=0
  export LD_LIBRARY_PATH="$HUB/rt"
  export HOME="$HUB"
  export TMPDIR="$HUB/tmp"
  export OPENDESK_BUILTIN_PLUGINS_DIRECTORY="$HUB/plugins"
  mkdir -p "$TMPDIR"
  "$HUB/rt/ld-linux-aarch64.so.1" --library-path "$HUB/rt" "$HUB/rt/node" "$HUB/cli/opendesk" serve \
    --hostname 127.0.0.1 --port "$PORT" --config-directory cfg "$@" > "$LOG" 2>&1 &
  echo $! > "$PIDFILE"
  echo "已启动 pid=$! 端口=$PORT 日志=$LOG"
}

stop() {
  if [ -f "$PIDFILE" ]; then
    kill -9 "$(cat "$PIDFILE")" 2>/dev/null
    rm -f "$PIDFILE"
    echo "已停止"
  else
    echo "未在运行"
  fi
}

status() {
  if [ -f "$PIDFILE" ] && kill -0 "$(cat "$PIDFILE")" 2>/dev/null; then
    P=$(cat "$PIDFILE")
    set -- $(grep VmRSS "/proc/$P/status")
    echo "运行中 pid=$P 内存=$((${2:-0} / 1024))MB"
  else
    echo "未在运行"
  fi
}

case "$1" in
  start) shift; start "$@" ;;
  stop) stop ;;
  status) status ;;
  *) echo "用法: $0 start|stop|status [serve 参数]"; exit 1 ;;
esac
