#!/bin/sh
# 在"系统调用规则复现器"下启动上游 OpenDesk 的 HTTP 服务并完成一轮对话，
# 列出运行过程中尝试过的、应用内不允许的系统调用。
# 前置：seccomp_replica 已放到 $HUB 下（由 make_seccomp_replica.py 生成并编译）；板子能访问模型服务。
# 用法：trace_serve.sh
HUB=${HUB:-/data/local/tmp/hub}
PORT=${HUB_PORT:-4096}
cd "$HUB" || exit 1
export GLIBC_TUNABLES=glibc.pthread.rseq=0
export LD_LIBRARY_PATH="$HUB/rt"
export HOME="$HUB"
export TMPDIR="$HUB/tmp"
export OPENDESK_BUILTIN_PLUGINS_DIRECTORY="$HUB/plugins"
NODE="$HUB/rt/ld-linux-aarch64.so.1 --library-path $HUB/rt $HUB/rt/node"
LOG="$HUB/trace-serve.log"

$NODE cli/opendesk serve --hostname 127.0.0.1 --port "$PORT" --config-directory cfg > /dev/null 2>&1 &
WARM_PID=$!
sleep 2
kill $WARM_PID 2>/dev/null

./seccomp_replica --trace rt/ld-linux-aarch64.so.1 --library-path "$HUB/rt" "$HUB/rt/node" \
  "$HUB/cli/opendesk" serve --hostname 127.0.0.1 --port "$PORT" --config-directory cfg > "$LOG" 2>&1 &
PID=$!

i=0
while [ $i -lt 90 ]; do
  OUT=$($NODE -e "fetch('http://127.0.0.1:$PORT/global/health').then(function(r){return r.text()}).then(function(t){console.log('HEALTH '+t)}).catch(function(e){console.log('WAIT')})" 2>/dev/null)
  case "$OUT" in
    *HEALTH*) break ;;
  esac
  if ! kill -0 $PID 2>/dev/null; then echo "服务进程已退出"; break; fi
  sleep 1
  i=$((i + 1))
done
echo "就绪等待 ${i} 秒：$OUT"

$NODE -e "
(async function () {
  const headers = { 'content-type': 'application/json' };
  const session = await (await fetch('http://127.0.0.1:$PORT/session', { method: 'POST', headers: headers, body: '{}' })).json();
  const started = Date.now();
  const response = await fetch('http://127.0.0.1:$PORT/session/' + session.id + '/message', {
    method: 'POST', headers: headers,
    body: JSON.stringify({ parts: [{ type: 'text', text: '请只回复两个字：你好' }] })
  });
  const message = await response.json();
  const text = (message.parts || []).filter(function (p) { return p.type === 'text'; }).map(function (p) { return p.text; }).join('');
  console.log('REPLY ' + JSON.stringify(text) + ' ' + (Date.now() - started) + 'ms');
})().catch(function (e) { console.log('ERR ' + e.message); });
" 2>&1

kill $PID 2>/dev/null
sleep 3
echo "--- 复现器汇总"
grep -a "复现器" "$LOG"
