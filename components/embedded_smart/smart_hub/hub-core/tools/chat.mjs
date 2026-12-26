// 从命令行向中枢服务的 /message 发送一句话，打印回复。调试慢路径时使用。
//
// 用法：
//   node tools/chat.mjs "把客厅灯打开"                      以所有者的身份发送
//   node tools/chat.mjs "你好" --identity '{"source":"voice","confidence":0.5}'   指定身份信息
//   node tools/chat.mjs --health                           查询是否就绪
//   node tools/chat.mjs --cancel                           取消正在处理的那一轮对话
//   可用 --url 指定地址，缺省为 http://127.0.0.1:8767
const args = process.argv.slice(2);
const opt = (name, fallback) => {
  const index = args.indexOf(name);
  return index >= 0 && args[index + 1] !== undefined ? args[index + 1] : fallback;
};
const base = opt('--url', 'http://127.0.0.1:8767').replace(/\/$/, '');
// 要说的话：不以 -- 开头，并且不紧跟在某个选项后面的参数（第一个参数前面没有选项）
const positional = args.filter((arg, index) => !arg.startsWith('--') && args[index - 1]?.startsWith('--') !== true);

async function call(path, body) {
  const response = await fetch(`${base}${path}`, {
    method: body === undefined ? 'GET' : 'POST',
    headers: { 'content-type': 'application/json; charset=utf-8' },
    body: body === undefined ? undefined : JSON.stringify(body),
    // 入口设备读取响应的超时时间不短于 agent.timeoutMs 加上 30 秒
    signal: AbortSignal.timeout(320000),
  });
  return { status: response.status, body: await response.json() };
}

try {
  if (args.includes('--health')) {
    console.log(JSON.stringify(await call('/health')));
  } else if (args.includes('--cancel')) {
    console.log(JSON.stringify(await call('/cancel', {})));
  } else {
    const text = positional.join(' ');
    if (!text) {
      console.error('用法：node tools/chat.mjs "要说的话" [--identity 身份信息的 JSON] [--url 地址]');
      process.exitCode = 2;
    } else {
      const identity = opt('--identity', '{"source":"panel","memberId":"owner"}');
      const result = await call('/message', { text, identity: JSON.parse(identity) });
      if (result.status !== 200) console.error(`HTTP ${result.status} ${JSON.stringify(result.body)}`);
      else if (result.body.ok) console.log(result.body.reply);
      else console.error(result.body.error);
      process.exitCode = result.body.ok ? 0 : 1;
    }
  }
} catch (error) {
  console.error(`连不上 ${base}：${error.message}`);
  process.exitCode = 1;
}
