// 修复 /cancel（OPHE-7 返工第 2 项）时在电脑上的验证：用真实的 OpenDesk 0.4.4 确认中止接口的请求体，
// 并确认进行中的一轮对话能被它中止。调用顺序和请求头与 hub-app 的网关相同。
// 这不是自动化测试：它需要真实的 OpenDesk 和模型服务，由使用者按需运行。
//
// 用法（在 hub-app 目录下）：
//   node tests/opendesk-abort.mjs
//
// 脚本自己启动上游 OpenDesk（电脑上的副本，默认在 ../hub-build/tmp-win32，可用环境变量 HUB_S2_OPENDESK_DIR
// 改），监听一个随机端口；模型配置取自 ../hub-build/cfg（可用 HUB_S2_OPENDESK_TEMPLATE 改），
// 只复制到临时目录使用，不输出它的内容。全程不访问本机的 8766 和 8767 端口（这两个端口转发到开发板）。
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import net from 'node:net';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const opendeskDir = path.resolve(process.env.HUB_S2_OPENDESK_DIR ?? path.join(here, '..', '..', 'hub-build', 'tmp-win32'));
const template = path.resolve(process.env.HUB_S2_OPENDESK_TEMPLATE ?? path.join(here, '..', '..', 'hub-build', 'cfg'));

/** 一句需要较长时间才能回答完的话，用来构造进行中的一轮对话 */
const LONG_QUESTION = '请写一篇约 800 字的短文，介绍智能家居的发展历史，直接输出正文。';
/** 发出这句话之后等这么久再中止，确保这一轮已经开始 */
const RUNNING_WAIT_MS = 2000;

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
    body,
    signal: AbortSignal.timeout(300000)
  });
  const text = await response.text();
  let json = null;
  try {
    json = JSON.parse(text);
  } catch {
    // 响应不是 JSON
  }
  return { status: response.status, json, text };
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

/** 取出一次回答里的文字和它的长度 */
function describe(result) {
  const text = (result.json?.parts ?? []).filter((part) => part.type === 'text').map((part) => part.text).join('');
  return `HTTP ${result.status}，error 字段 ${result.json?.error === undefined ? '没有' : '有'}，文字 ${text.length} 字`;
}

const port = await freePort();
const temp = fs.mkdtempSync(path.join(os.tmpdir(), 'hub-abort-'));
const configDir = path.join(temp, 'cfg');
const workdir = path.join(temp, 'workspace');
fs.mkdirSync(workdir);
fs.cpSync(template, configDir, { recursive: true, filter: (src) => !/[/\\]logs([/\\]|$)/.test(src) });
const desk = await startOpenDesk(configDir, workdir, port);
try {
  console.log(`OpenDesk ${desk.base}，Node ${process.version}`);

  // 1. 没有进行中的对话时，中止接口对两种请求体的响应
  for (const [label, body] of [['{}', '{}'], ['空字符串', '']]) {
    const created = await upstream(desk.base, 'POST', '/session', '{}', workdir);
    const result = await upstream(desk.base, 'POST', `/session/${created.json.id}/abort`, body, workdir);
    console.log(`1. 没有进行中的对话，请求体为${label}：HTTP ${result.status} ${result.text.slice(0, 40)}`);
    await upstream(desk.base, 'DELETE', `/session/${created.json.id}`, undefined, workdir).catch(() => undefined);
  }

  // 2. 进行中的一轮对话：发出一句话，等它开始，再用 {} 中止
  for (const abort of [true, false]) {
    const created = await upstream(desk.base, 'POST', '/session', '{}', workdir);
    const id = created.json.id;
    const started = Date.now();
    const turn = upstream(desk.base, 'POST', `/session/${id}/message`, JSON.stringify({ parts: [{ type: 'text', text: LONG_QUESTION }] }),
      workdir);
    if (abort) {
      await sleep(RUNNING_WAIT_MS);
      const stopped = await upstream(desk.base, 'POST', `/session/${id}/abort`, '{}', workdir);
      const result = await turn;
      console.log(`2. 进行中（${RUNNING_WAIT_MS / 1000} 秒后中止）：中止接口 HTTP ${stopped.status}；这一轮在 ${Date.now() - started}ms 结束，${describe(result)}`);
    } else {
      const result = await turn;
      console.log(`3. 对照（不中止）：这一轮在 ${Date.now() - started}ms 结束，${describe(result)}`);
    }
    await upstream(desk.base, 'DELETE', `/session/${id}`, undefined, workdir).catch(() => undefined);
  }
} finally {
  desk.stop();
  fs.rmSync(temp, { recursive: true, force: true });
}
