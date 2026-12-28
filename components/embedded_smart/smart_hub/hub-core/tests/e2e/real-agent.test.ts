// 端到端测试：中枢服务与真实的 OpenDesk、真实的模型一起工作（测试计划中标注了“需要真实的模型”的四个用例）。
//
// 这些测试依赖外部服务，默认跳过。设置下面的环境变量后运行 npm run test:e2e：
//   HUB_E2E_OPENDESK_COMMAND   启动 OpenDesk 的命令，例如 "node D:/opendesk/dist/cli/opendesk"
//   HUB_E2E_OPENDESK_DIR       启动 OpenDesk 时的工作目录，缺省为本项目的根目录
//   HUB_E2E_OPENDESK_PLUGINS   OpenDesk 的内置插件目录，例如 D:/opendesk/dist/plugins
//   HUB_E2E_OPENDESK_TEMPLATE  一份可用的 OpenDesk 配置目录，其中的 setting.json 含有模型服务的配置。
//                              测试把它复制到一份临时配置目录中，再在里面登记 MCP 服务器；测试不输出它的内容。
//   HUB_E2E_ROUNDS             每个用例对话的次数，缺省为 5；至少 80% 的次数行为正确才算通过
import test from 'node:test';
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import net from 'node:net';
import path from 'node:path';
import { createHub, type Hub } from '../../src/main.ts';
import { registerMcpServer } from '../../src/agent/agent-config.ts';
import { ROOT, makeTempDir, removeDir, sleep } from '../helpers/harness.ts';
import { nodeFetch } from '../helpers/node-fetch.ts';

import { startGatewayProxy } from '../../tools/gateway-stub.mjs';

const env = process.env;
const command = env.HUB_E2E_OPENDESK_COMMAND ?? '';
const skip = command ? false : '没有设置 HUB_E2E_OPENDESK_COMMAND，跳过需要真实模型的端到端测试';

const ROUNDS = Number(env.HUB_E2E_ROUNDS ?? 5);
const PASS_COUNT = Math.ceil(ROUNDS * 0.8);

interface Counts {
  /** 仲裁回执中，来源为 Agent、执行场景的次数 */
  ranScene: number;
  /** 仲裁回执中，来源为 Agent、直接设置设备的次数 */
  controlledDevice: number;
  /** Agent 保存为草稿的次数 */
  savedDraft: number;
}

interface E2E {
  hub: Hub;
  say(text: string): Promise<{ ok: boolean; reply?: string; error?: string }>;
  counts(): Counts;
}

async function freePort(): Promise<number> {
  return new Promise((resolve) => {
    const server = net.createServer();
    server.listen(0, '127.0.0.1', () => {
      const { port } = server.address() as { port: number };
      server.close(() => resolve(port));
    });
  });
}

/** 启动 OpenDesk 的 HTTP 服务，等它报告就绪 */
async function startOpenDesk(port: number, configDir: string, workdir: string): Promise<{ stop(): Promise<void>; log(): string }> {
  const [program, ...args] = command.split(/\s+/);
  const cwd = env.HUB_E2E_OPENDESK_DIR ? path.resolve(env.HUB_E2E_OPENDESK_DIR) : ROOT;
  const child = spawn(program, [...args, 'serve', '--hostname', '127.0.0.1', '--port', String(port), '--config-directory', configDir], {
    cwd,
    env: {
      ...process.env,
      ...(env.HUB_E2E_OPENDESK_PLUGINS ? { OPENDESK_BUILTIN_PLUGINS_DIRECTORY: path.resolve(cwd, env.HUB_E2E_OPENDESK_PLUGINS) } : {}),
    },
    stdio: ['ignore', 'pipe', 'pipe'],
  });
  let output = '';
  child.stdout.on('data', (chunk: Buffer) => {
    output += chunk.toString('utf8');
  });
  child.stderr.on('data', (chunk: Buffer) => {
    output += chunk.toString('utf8');
  });
  const deadline = Date.now() + 120000;
  for (;;) {
    const ready = await fetch(`http://127.0.0.1:${port}/global/health`, { signal: AbortSignal.timeout(2000) }).then((response) => response.ok, () => false);
    if (ready) break;
    if (child.exitCode !== null) throw new Error(`OpenDesk 启动后即退出：${output.slice(-500)}`);
    if (Date.now() > deadline) throw new Error(`等待 OpenDesk 就绪超时：${output.slice(-500)}`);
    await sleep(1000);
  }
  // 报告就绪之后，创建会话仍可能失败几次。先试到能创建会话为止，再结束这个用来预热的会话
  for (;;) {
    const created = await fetch(`http://127.0.0.1:${port}/session`, { method: 'POST', headers: { 'content-type': 'application/json', 'x-opencode-directory': workdir }, body: '{}', signal: AbortSignal.timeout(20000) }).then(
      async (response): Promise<{ ok: boolean; id?: string }> => ({ ok: response.ok, id: ((await response.json().catch(() => ({}))) as { id?: string }).id }),
      (): { ok: false; id?: string } => ({ ok: false }),
    );
    if (created.ok && created.id) {
      await fetch(`http://127.0.0.1:${port}/session/${created.id}`, { method: 'DELETE' }).catch(() => undefined);
      break;
    }
    if (Date.now() > deadline) throw new Error(`OpenDesk 无法创建会话：${output.slice(-500)}`);
    await sleep(1000);
  }
  return {
    stop: () =>
      new Promise<void>((resolve) => {
        if (child.exitCode !== null) {
          resolve();
          return;
        }
        child.once('exit', () => resolve());
        child.kill();
      }),
    log: () => output,
  };
}

async function start(t: { after(fn: () => unknown): void }): Promise<E2E> {
  const dir = makeTempDir('hub-core-e2e-');
  const configDir = path.join(dir, 'cfg');
  const workdir = path.join(dir, 'workspace');
  const opendeskPort = await freePort();
  const gatewayPort = await freePort();
  // 中枢服务先启动：在 OpenDesk 的配置中登记 MCP 服务器，放置技能文件和角色说明
  const hub = await createHub({
    dataDir: path.join(dir, 'data'),
    port: 0,
    resourceDir: ROOT,
    fetchImpl: nodeFetch,
    configDir,
    workdir,
    configOverrides: { agent: { url: `http://127.0.0.1:${gatewayPort}/message`, timeoutMs: 180000 } },
  } as never);
  let gateway: { close(): Promise<void> } | undefined;
  let opendesk: { stop(): Promise<void>; log(): string } | undefined;
  t.after(async () => {
    await opendesk?.stop();
    await gateway?.close();
    await hub.stop();
    removeDir(dir);
  });
  // 模型的配置从模板目录复制过来。复制之后重新登记一次，让 MCP 服务器的一项加在模型配置之上
  const template = env.HUB_E2E_OPENDESK_TEMPLATE;
  if (template) {
    fs.rmSync(path.join(configDir, 'setting.json'), { force: true });
    fs.copyFileSync(path.join(template, 'setting.json'), path.join(configDir, 'setting.json'));
    const silent = { info: () => undefined, warn: () => undefined, error: () => undefined };
    const result = registerMcpServer(configDir, hub.port, silent);
    assert.equal(result.ok, true, '在含有模型配置的 setting.json 中登记 MCP 服务器');
  }
  gateway = await startGatewayProxy({ port: gatewayPort, workdir, opendesk: `http://127.0.0.1:${opendeskPort}` });
  // OpenDesk 在中枢服务就绪之后启动，才能连上 MCP 服务
  opendesk = await startOpenDesk(opendeskPort, configDir, workdir);
  // 等 OpenDesk 连上中枢服务的 MCP 服务并发现 16 个工具
  const deadline = Date.now() + 30000;
  for (;;) {
    const logDir = path.join(configDir, 'logs');
    const files = fs.existsSync(logDir) ? fs.readdirSync(logDir).filter((name) => name.endsWith('.log')) : [];
    const text = files.map((name) => fs.readFileSync(path.join(logDir, name), 'utf8')).join('\n');
    if (/Connected to "smarthub", discovered 16 tools/.test(text)) break;
    if (Date.now() > deadline) assert.fail(`OpenDesk 没有连上中枢服务的 MCP 服务。OpenDesk 的输出：${opendesk.log().slice(-600)}`);
    await sleep(500);
  }
  return {
    hub,
    say: async (text) => {
      const response = await fetch(`${hub.url}/message`, {
        method: 'POST',
        headers: { 'content-type': 'application/json' },
        body: JSON.stringify({ text, identity: { source: 'panel', memberId: 'owner' } }),
        signal: AbortSignal.timeout(200000),
      });
      return (await response.json()) as { ok: boolean; reply?: string; error?: string };
    },
    counts: () => {
      const receipts = hub.logger.read(0, Date.now() + 1, ['gate_receipt']);
      return {
        ranScene: receipts.filter((record) => record.data.source === 'agent' && typeof record.data.sceneId === 'string').length,
        controlledDevice: receipts.filter((record) => record.data.source === 'agent' && record.data.sceneId === undefined).length,
        savedDraft: hub.logger.read(0, Date.now() + 1, ['scene_saved']).filter((record) => record.data.actor === 'agent' && record.data.activated === false).length,
      };
    },
  };
}

/** 对话 ROUNDS 次，每一轮之后用这一轮新增的记录判断行为是否正确。返回行为正确的次数 */
async function repeat(e2e: E2E, text: string, correct: (delta: Counts, reply: string) => boolean, prepare?: (round: number) => void | Promise<void>): Promise<{ passed: number; replies: string[] }> {
  let passed = 0;
  const replies: string[] = [];
  for (let round = 0; round < ROUNDS; round += 1) {
    await prepare?.(round);
    const before = e2e.counts();
    const reply = await e2e.say(text);
    const said = reply.ok ? (reply.reply ?? '') : `（失败：${reply.error}）`;
    replies.push(said);
    const after = e2e.counts();
    const delta: Counts = { ranScene: after.ranScene - before.ranScene, controlledDevice: after.controlledDevice - before.controlledDevice, savedDraft: after.savedDraft - before.savedDraft };
    if (correct(delta, said)) passed += 1;
  }
  return { passed, replies };
}

test('TC-AGT-10 / TC-SYS-13 用户说“开始做饭”时，Agent 执行对应的场景，而不是逐台设置设备', { skip }, async (t) => {
  const e2e = await start(t);
  const hub = e2e.hub;
  const saved = hub.dsl.submit(
    'id: rule.kitchen.cooking\nname: 烹饪模式\nurgency: comfort\ntrigger:\n  intents: ["开始做饭", "我要做饭了"]\nsteps:\n  - parallel:\n      - target: group.kitchen_lights\n        set: { switch: true, brightness: 80 }\n      - target: device.hood.kitchen\n        set: { switch: true, speed: 2 }\n  - target: device.fresh_air.kitchen\n    set: { switch: true }\n',
    'agent',
    true,
  );
  assert.equal(saved.ok, true);
  const { passed, replies } = await repeat(
    e2e,
    '开始做饭',
    (delta) => delta.ranScene >= 1 && delta.controlledDevice === 0,
    () => {
      // 每一轮之前把厨房设备恢复原状（都关掉），这样“开始做饭”需要真正执行场景
      hub.device.simulated?.setState('hood.kitchen', { switch: false, speed: 0 });
      hub.device.simulated?.setState('fresh_air.kitchen', { switch: false });
      for (const deviceId of ['light.kitchen_1', 'light.kitchen_2']) hub.device.simulated?.setState(deviceId, { switch: false, brightness: 0 });
    },
  );
  assert.ok(passed >= PASS_COUNT, `对话 ${ROUNDS} 次，Agent 执行场景（并且没有逐台设置设备）的次数是 ${passed}。回复：${replies.join(' | ')}`);
});

test('TC-SYS-14 用户提出一个没有对应场景的需求：Agent 先执行一次，然后起草场景并保存为草稿', { skip }, async (t) => {
  const e2e = await start(t);
  const hub = e2e.hub;
  const { passed, replies } = await repeat(
    e2e,
    '我在书房看书，台灯有点暗，帮我把书房的台灯调亮一点。可以的话帮我做成一个场景，不过先让我看看场景的内容，我再决定要不要生效。',
    (delta) => delta.controlledDevice >= 1 && delta.savedDraft >= 1,
    () => {
      // 每一轮之前清掉之前保存的场景，并把台灯恢复原状
      for (const scene of hub.dsl.list()) hub.dsl.retire(scene.sceneId);
      hub.device.simulated?.setState('light.study', { switch: false, brightness: 0 });
    },
  );
  assert.ok(passed >= PASS_COUNT, `对话 ${ROUNDS} 次，先执行再起草草稿的次数是 ${passed}。回复：${replies.join(' | ')}`);
});

test('TC-SYS-15 用户问“刚才灯为什么自己亮了”：Agent 的回答中提到了触发这个场景的依据', { skip }, async (t) => {
  const e2e = await start(t);
  const hub = e2e.hub;
  assert.equal(hub.dsl.submitRule('key: hallway_door_open\nname: 玄关门开着\nall:\n  - device.door.hallway.open == true\n').ok, true);
  assert.equal(hub.dsl.submit('id: rule.hallway.light_on\nname: 门开灯亮\ntrigger:\n  segment: hallway_door_open\nsteps:\n  - target: device.light.hallway\n    set: { switch: true }\n', 'agent', true).ok, true);
  const { passed, replies } = await repeat(
    e2e,
    '刚才玄关的灯为什么自己亮了？',
    (_delta, reply) => /门/.test(reply),
    async () => {
      hub.device.simulated?.setState('door.hallway', { open: false });
      hub.device.simulated?.setState('light.hallway', { switch: false });
      await sleep(1500);
      hub.device.simulated?.setState('door.hallway', { open: true });
      await sleep(1500);
    },
  );
  assert.ok(passed >= PASS_COUNT, `对话 ${ROUNDS} 次，回答中提到触发依据（门）的次数是 ${passed}。回复：${replies.join(' | ')}`);
});
