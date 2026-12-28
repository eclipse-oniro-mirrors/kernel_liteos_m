#!/bin/sh
# 板子上直接运行上游 OpenDesk CLI（无 HAP），用于 Agent 上板调试。
# 用法：run_cli.sh <输出文件> <CLI 参数...>   例：run_cli.sh /data/local/tmp/hub/out.txt --headless -c "你好" --config-directory cfg
# 说明：Node 与 glibc 都由运行时目录自带，经加载器启动；系统自带的 musl 加载器不参与。
HUB=${HUB:-/data/local/tmp/hub}
OUT=$1
shift
cd "$HUB" || exit 1
export GLIBC_TUNABLES=glibc.pthread.rseq=0
export LD_LIBRARY_PATH="$HUB/rt"
export HOME="$HUB"
export TMPDIR="$HUB/tmp"
export OPENDESK_BUILTIN_PLUGINS_DIRECTORY="$HUB/plugins"
mkdir -p "$TMPDIR"
chmod -R a+rX "$HUB" 2>/dev/null

START=$(date +%s)
"$HUB/rt/ld-linux-aarch64.so.1" --library-path "$HUB/rt" "$HUB/rt/node" "$HUB/cli/opendesk" "$@" > "$OUT" 2>&1 &
PID=$!
HWM=0
RSS=0
while kill -0 "$PID" 2>/dev/null; do
  # 板子没有 tr/awk，用字段拆分取数值：VmHWM: <kB> kB
  set -- $(grep VmHWM "/proc/$PID/status" 2>/dev/null)
  H=$2
  set -- $(grep VmRSS "/proc/$PID/status" 2>/dev/null)
  R=$2
  [ -n "$H" ] && HWM=$H
  [ -n "$R" ] && RSS=$R
  sleep 0.5
done
wait "$PID"
CODE=$?
echo "EXIT=$CODE 耗时=$(( $(date +%s) - START ))秒 峰值内存=$((HWM / 1024))MB 结束时内存=$((RSS / 1024))MB"
