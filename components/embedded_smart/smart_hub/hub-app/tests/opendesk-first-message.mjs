// OPHE-7 补充指令 S2 在电脑上的复现：按 hub-app 网关调用上游 OpenDesk 的顺序——创建会话后立即发送第一句话——
// 记录每一次得到的状态码，用来确认“新建会话后的第一句话会返回 404，稍后重发即可”。
// 这不是自动化测试：它需要真实的 OpenDesk 和模型服务，由使用者按需运行。
//
// 用法（在 hub-app 目录下）：
//   node tests/opendesk-first-message.mjs [对话的轮数，默认 3]
//
// 不带参数时，脚本自己启动上游 OpenDesk（电脑上的副本，默认在 ../hub-build/tmp-win32，可用环境变量
// HUB_S2_OPENDESK_DIR 改），监听一个随机端口；模型配置取自 ../hub-build/cfg（可用 HUB_S2_OPENDESK_TEMPLATE 改），
// 只复制到临时目录使用，不输出它的内容。全程不访问本机的 8766 和 8767 端口（这两个端口转发到开发板）。
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import net from 'node:net';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const ROUNDS = Number(process.argv[2] ?? 3);
const RETRIES = 5;
const RETRY_DELAY_MS = 1000;
const here = path.dirname(fileURLToPath(import.meta.url));
const opendeskDir = path.resolve(process.env.HUB_S2_OPENDESK_DIR ?? path.join(here, '..', '..', 'hub-build', 'tmp-win32'));
const template = path.resolve(process.env.HUB_S2_OPENDESK_TEMPLATE ?? path.join(here, '..', '..', 'hub-build', 'cfg'));

function freePort() {
  return new Promise((resolve, reject) => {
    const server = net.createServer();
    server.once('error', reject);
    server.listen(0, '127.0.0.1', () => {
      const { port } = server.address();
      server.close(() => resolve(port));
    });
  });
}

function sleep(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

/** 与 hub-app 的网关相同的请求头 */
function headers(workdir) {
  return { 'content-type': 'application/json', 'x-opencode-directory': workdir };
}

async function upstream(base, method, route, body, workdir) {
  const response = await fetch(`${base}${route}`, {
    method,
    headers: headers(workdir),
    body: body === undefined ? undefined : JSON.stringify(body),
    signal: AbortSignal.timeout(300000)
  });
  const text = await response.text();
  let json = null;
  try {
    json = JSON.parse(text);
  } catch {
    // 响应不是 JSON
  }
  return { status: response.status, json };
}

async function startOpenDesk(configDir, workdir, port) {
  const child = spawn(process.execPath, [path.join(opendeskDir, 'cli', 'opendesk'), 'serve', '--hostname', '127.0.0.1',
    '--port', String(port), '--config-directory', configDir], {
    cwd: opendeskDir,
    env: { ...process.env, OPENDESK_BUILTIN_PLUGINS_DIRECTORY: path.join(opendeskDir, 'plugins') },
    stdio: ['ignore', 'pipe', 'pipe']
  });
  let output = '';
  child.stdout.on('data', (chunk) => {
    output += chunk.toString('utf8');
  });
  child.stderr.on('data', (chunk) => {
    output += chunk.toString('utf8');
  });
  const base = `http://127.0.0.1:${port}`;
  const deadline = Date.now() + 120000;
  for (;;) {
    const ready = await fetch(`${base}/global/health`, { signal: AbortSignal.timeout(2000) }).then((r) => r.ok, () => false);
    if (ready) {
      return { base, stop: () => child.kill() };
    }
    if (child.exitCode !== null) {
      throw new Error(`OpenDesk 启动后即退出：${output.slice(-300)}`);
    }
    if (Date.now() > deadline) {
      throw new Error('等待 OpenDesk 就绪超时');
    }
    await sleep(1000);
  }
}

const port = await freePort();
const temp = fs.mkdtempSync(path.join(os.tmpdir(), 'hub-s2-'));
const configDir = path.join(temp, 'cfg');
const workdir = path.join(temp, 'workspace');
fs.mkdirSync(workdir);
fs.cpSync(template, configDir, { recursive: true, filter: (src) => !/[/\\]logs([/\\]|$)/.test(src) });
const desk = await startOpenDesk(configDir, workdir, port);
let firstTryOk = 0;
try {
  console.log(`OpenDesk ${desk.base}，Node ${process.version}，共 ${ROUNDS} 轮`);
  for (let round = 1; round <= ROUNDS; round++) {
    const created = await upstream(desk.base, 'POST', '/session', {}, workdir);
    if (created.status !== 200 || !created.json?.id) {
      console.log(`第 ${round} 轮：创建会话失败，HTTP ${created.status}`);
      continue;
    }
    const id = created.json.id;
    const started = Date.now();
    const attempts = [];
    let message;
    for (let attempt = 0; ; attempt++) {
      message = await upstream(desk.base, 'POST', `/session/${id}/message`, { parts: [{ type: 'text', text: '请只回复一个字：好' }] }, workdir);
      attempts.push(`${message.status}@${Date.now() - started}ms`);
      if (message.status !== 404 || attempt >= RETRIES) {
        break;
      }
      await sleep(RETRY_DELAY_MS);
    }
    if (attempts.length === 1 && message.status === 200) {
      firstTryOk += 1;
    }
    const reply = (message.json?.parts ?? []).filter((part) => part.type === 'text').map((part) => part.text).join('');
    console.log(`第 ${round} 轮：${attempts.join(' → ')}${message.status === 200 ? `，回答：${reply.slice(0, 30)}` : `，没有拿到回答`}`);
    await upstream(desk.base, 'DELETE', `/session/${id}`, undefined, workdir).catch(() => undefined);
  }
} finally {
  desk.stop();
  fs.rmSync(temp, { recursive: true, force: true });
}
console.log(`第一次发送就成功的轮数：${firstTryOk}/${ROUNDS}`);
