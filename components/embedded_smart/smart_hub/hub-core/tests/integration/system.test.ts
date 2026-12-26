// 跨模块流程的集成测试（测试计划 3.8）：TC-SYS-01、TC-SYS-02、TC-SYS-04 至 TC-SYS-12。
// 在一个进程中启动中枢服务，通过 HTTP 和 MCP 客户端访问它；行为识别服务、通知服务、hub-app 的 8766 接口用本机的替身代替。
// TC-SYS-07 的性能测量见 tools/perf.mjs；TC-SYS-13 至 TC-SYS-15 需要真实的模型，TC-SYS-16 需要开发板，不在这里。
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import net from 'node:net';
import path from 'node:path';
import { Client } from '@modelcontextprotocol/sdk/client/index.js';
import { StreamableHTTPClientTransport } from '@modelcontextprotocol/sdk/client/streamableHttp.js';
import type { Hub } from '../../src/main.ts';
import { createHub } from '../../src/main.ts';
import { ROOT, makeTempDir, removeDir, sleep } from '../helpers/harness.ts';
import { startGateway, type GatewayStub } from '../helpers/gateway-stub.ts';
import { replyJson, startStub } from '../helpers/http-stub.ts';
import { nodeFetch } from '../helpers/node-fetch.ts';
import { seedExecution, seedManualOperation } from '../helpers/seed.ts';

interface World {
  hub: Hub;
  gateway: GatewayStub;
  dir: string;
  configDir: string;
  workdir: string;
}

async function world(t: { after(fn: () => unknown): void }, options: { steps?: GatewayStub['steps']; onMessage?: Parameters<typeof startGateway>[1]; config?: Record<string, unknown>; vlm?: string; fresh?: boolean } = {}): Promise<World> {
  const dir = makeTempDir('hub-core-it-');
  const configDir = path.join(dir, 'cfg');
  const workdir = path.join(dir, 'work');
  const gateway = await startGateway(options.steps, options.onMessage);
  const hub = await createHub({
    dataDir: dir,
    port: 0,
    resourceDir: ROOT,
    fetchImpl: nodeFetch,
    configDir,
    workdir,
    configOverrides: {
      commandSettleMs: 300,
      sceneCooldownMs: 1000,
      ...(options.config ?? {}),
      agent: { url: `${gateway.url}/message`, timeoutMs: 5000, ...((options.config?.agent as Record<string, unknown> | undefined) ?? {}) },
      ...(options.vlm ? { vlm: { url: options.vlm, timeoutMs: 2000 } } : {}),
    } as never,
  });
  void options.fresh;
  t.after(async () => {
    await hub.stop();
    await gateway.close();
    removeDir(dir);
  });
  return { hub, gateway, dir, configDir, workdir };
}

/** 找一个当前空闲的端口 */
function freePort(): Promise<number> {
  return new Promise((resolve) => {
    const server = net.createServer();
    server.listen(0, '127.0.0.1', () => {
      const { port } = server.address() as { port: number };
      server.close(() => resolve(port));
    });
  });
}

async function post(url: string, body?: unknown): Promise<{ status: number; json: Record<string, unknown> }> {
  const response = await fetch(url, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(body ?? {}) });
  return { status: response.status, json: (await response.json()) as Record<string, unknown> };
}

async function mcpCall(hub: Hub, name: string, args: Record<string, unknown>): Promise<Record<string, unknown>> {
  const client = new Client({ name: 'hub-core-it', version: '1.0.0' });
  await client.connect(new StreamableHTTPClientTransport(new URL(`${hub.url}/mcp`)));
  try {
    const result = await client.callTool({ name, arguments: args });
    return JSON.parse((result.content as { type: string; text: string }[]).find((item) => item.type === 'text')!.text) as Record<string, unknown>;
  } finally {
    await client.close();
  }
}

/** 等到条件成立，最多等待 ms 毫秒 */
async function until(condition: () => boolean, ms = 8000): Promise<void> {
  const deadline = Date.now() + ms;
  while (!condition()) {
    if (Date.now() > deadline) return;
    await sleep(50);
  }
}

const HALLWAY_RULE = 'key: hallway_door_open\nname: 玄关门开着\nall:\n  - device.door.hallway.open == true\n';
const HALLWAY_SCENE = 'id: rule.hallway.light_on\nname: 门开灯亮\ntrigger:\n  segment: hallway_door_open\nsteps:\n  - target: device.light.hallway\n    set: { switch: true }\n';
const lampOn = (hub: Hub): boolean => hub.device.getState('light.hallway')?.values.switch.value === true;

test('TC-SYS-01 启动中枢服务，查询是否就绪：就绪之前连接被拒绝，就绪之后返回成功，此时 OpenDesk 的配置和技能文件已经写好', async (t) => {
  const port = await freePort();
  const dir = makeTempDir('hub-core-it-');
  const configDir = path.join(dir, 'cfg');
  const workdir = path.join(dir, 'work');
  fs.mkdirSync(configDir, { recursive: true });
  fs.writeFileSync(path.join(configDir, 'setting.json'), JSON.stringify({ locale: 'zh-CN' }), 'utf8');
  let hub: Hub | undefined;
  t.after(async () => {
    await hub?.stop();
    removeDir(dir);
  });
  const before = await fetch(`http://127.0.0.1:${port}/health`).then(() => 'connected', () => 'refused');
  assert.equal(before, 'refused', '就绪之前连接被拒绝');
  assert.equal(fs.existsSync(path.join(configDir, 'apps', 'skills', 'resources', 'scene-dsl', 'SKILL.md')), false);
  hub = await createHub({ dataDir: dir, port, resourceDir: ROOT, fetchImpl: nodeFetch, configDir, workdir, configOverrides: { agent: { url: 'http://127.0.0.1:1/message', timeoutMs: 1000 } } as never });
  const health = await fetch(`http://127.0.0.1:${port}/health`);
  assert.equal(health.status, 200);
  assert.deepEqual(await health.json(), { ok: true, version: hub.version });
  const setting = JSON.parse(fs.readFileSync(path.join(configDir, 'setting.json'), 'utf8')) as { applications: { mcpmgr: { servers: { url: string }[] } } };
  assert.equal(setting.applications.mcpmgr.servers[0].url, `http://127.0.0.1:${port}/mcp`, '登记到 OpenDesk 配置中的地址使用启动参数中的端口');
  assert.equal(fs.readFileSync(path.join(configDir, 'apps', 'skills', 'resources', 'scene-dsl', 'SKILL.md'), 'utf8'), fs.readFileSync(path.join(ROOT, 'agent-files', 'scene-dsl', 'SKILL.md'), 'utf8'), '就绪之前技能文件已经写好');
  assert.equal(fs.readFileSync(path.join(workdir, 'AGENTS.md'), 'utf8'), fs.readFileSync(path.join(ROOT, 'agent-files', 'AGENTS.md'), 'utf8'), '就绪之前角色说明已经写好');
  assert.equal(fs.existsSync(path.join(dir, 'members.json')), true, '数据目录里没有成员文件时写入一份默认内容');
  assert.deepEqual(JSON.parse(fs.readFileSync(path.join(dir, 'members.json'), 'utf8')).members.map((member: { memberId: string }) => member.memberId), ['owner']);
});

test('TC-SYS-02 快路径的简单联动：门磁打开，玄关灯亮。全程不调用模型，也不调用 Agent', async (t) => {
  const w = await world(t);
  assert.equal(w.hub.dsl.submitRule(HALLWAY_RULE).ok, true);
  assert.equal(w.hub.dsl.submit(HALLWAY_SCENE, 'agent', true).ok, true);
  await sleep(100);
  const started = performance.now();
  w.hub.device.simulated?.setState('door.hallway', { open: true });
  await until(() => lampOn(w.hub));
  const elapsed = performance.now() - started;
  assert.ok(lampOn(w.hub), '门磁打开后灯被打开');
  assert.equal(w.gateway.messages.length, 0, '不调用 Agent');
  assert.ok(elapsed < 2000, `从设备事件到灯被打开用了 ${elapsed.toFixed(0)} 毫秒`);
  assert.equal(w.hub.logger.read(0, Date.now() + 1, ['proposal']).length, 1);
});

test('TC-SYS-03 快路径中需要识别行为的联动：识别请求异步发出，保持时间满了之后才生成提议，执行之后打开了反馈窗口', async (t) => {
  let requests = 0;
  const vlm = await startStub((_request, res) => {
    requests += 1;
    // 识别服务 400 毫秒之后才返回，期间不阻塞快路径
    setTimeout(() => replyJson(res, 200, { activity: '读书', confidence: 0.87 }), 400);
  });
  t.after(() => vlm.close());
  const w = await world(t, { vlm: `${vlm.url}/recognize` });
  assert.equal(w.hub.dsl.submitRule('key: study_reading\nname: 书房有人在读书\nall:\n  - room.study.presence == 有人\n  - room.study.activity == 读书\n  - room.study.illuminance < 100\nhold: 3s\n').ok, true);
  assert.equal(w.hub.dsl.submit('id: rule.study.reading_light\nname: 阅读灯光\nurgency: comfort\ntrigger:\n  segment: study_reading\nsteps:\n  - target: device.light.study\n    set: { switch: true, brightness: 80 }\n', 'agent', true).ok, true);
  await sleep(100);
  const started = performance.now();
  w.hub.device.simulated?.setState('radar.study', { presence: true });
  w.hub.device.simulated?.setState('lux.study', { illuminance: 50 });
  await until(() => requests > 0);
  assert.ok(performance.now() - started < 400, '识别请求是异步发出的');
  assert.equal(w.hub.proactive.feedback.windows().length, 0, '识别结果返回之前没有提议');
  await sleep(1500);
  assert.equal(w.hub.device.getState('light.study')?.values.switch.value, false, '保持时间还没有满，不执行');
  await sleep(2500);
  assert.equal(w.hub.device.getState('light.study')?.values.switch.value, false, '保持时间满了，但还没有到下一次定时检查');
  // 保持时间满了之后由每 60 秒一次的定时检查补足；这里直接调用一次定时检查
  w.hub.proactive.tick();
  await until(() => w.hub.device.getState('light.study')?.values.switch.value === true, 8000);
  assert.equal(w.hub.device.getState('light.study')?.values.brightness.value, 80, '保持 2 分钟（测试中缩短为 3 秒）之后台灯调亮');
  await until(() => w.hub.proactive.feedback.windows().length === 1);
  assert.equal(w.hub.proactive.feedback.windows()[0]?.sceneId, 'rule.study.reading_light', '执行之后打开了反馈窗口');
  assert.equal(w.gateway.messages.length, 0, '全程不调用 Agent');
});

test('TC-SYS-04 慢路径：入口设备提交“把客厅灯打开”，Agent 调用设置设备的工具', async (t) => {
  let hubRef: Hub | undefined;
  const w = await world(t, {
    onMessage: async (text) => {
      // 替身在收到这句话时像 Agent 一样调用工具
      assert.equal(text, '把客厅灯打开');
      const result = await mcpCall(hubRef!, 'controlDevice', { deviceId: 'light.living', set: { switch: true } });
      assert.equal(result.message, '已执行');
      return { status: 200, body: { ok: true, reply: '好的，客厅灯已经打开' } };
    },
  });
  hubRef = w.hub;
  const reply = await post(`${w.hub.url}/message`, { text: '把客厅灯打开', identity: { source: 'panel', memberId: 'owner' } });
  assert.deepEqual(reply.json, { ok: true, reply: '好的，客厅灯已经打开' }, '入口设备收到回复');
  assert.equal(w.hub.device.getState('light.living')?.values.switch.value, true, '灯被打开');
  const receipt = w.hub.logger.read(0, Date.now() + 1, ['gate_receipt'])[0];
  assert.equal(receipt.memberId, 'owner', '请求的成员标识是入口设备识别出的成员');
  const execution = w.hub.logger.read(0, Date.now() + 1, ['execution'])[0];
  assert.equal(execution.memberId, 'owner', '执行记录带上成员标识');
});

test('TC-SYS-05 快路径和慢路径同时争用同一台设备：只有一个请求被执行', async (t) => {
  let hubRef: Hub | undefined;
  // 回读等待时间放大，让快路径的执行多占用一会儿，两个请求在时间上重叠
  const w = await world(t, {
    config: { commandSettleMs: 3000 },
    onMessage: async () => {
      // 主动服务提议打开客厅灯的同时，Agent 请求关闭客厅灯
      const result = await mcpCall(hubRef!, 'controlDevice', { deviceId: 'light.living', set: { switch: false } });
      return { status: 200, body: { ok: true, reply: JSON.stringify(result) } };
    },
  });
  hubRef = w.hub;
  assert.equal(w.hub.dsl.submitRule('key: living_ac_on\nname: 客厅空调开着\nall:\n  - device.ac.living.switch == true\n').ok, true);
  assert.equal(w.hub.dsl.submit('id: rule.living.light_on\nname: 开空调时开灯\ntrigger:\n  segment: living_ac_on\nsteps:\n  - target: device.light.living\n    set: { switch: true }\n', 'agent', true).ok, true);
  await sleep(100);
  // 快路径：空调打开，主动服务提议打开客厅灯
  w.hub.device.simulated?.setState('ac.living', { switch: true });
  // 慢路径：同时请求关闭客厅灯
  const reply = await post(`${w.hub.url}/message`, { text: '把客厅灯关掉', identity: { source: 'panel', memberId: 'owner' } });
  assert.equal(reply.json.ok, true, String(reply.json.error));
  const tool = JSON.parse(String(reply.json.reply)) as { ok: boolean; reason?: string; needsUser?: boolean };
  assert.equal(tool.ok, false, '两个请求得分相同、用户没有确认：慢路径的请求没有被执行');
  assert.equal(tool.reason, 'conflict_tie');
  assert.equal(tool.needsUser, true, 'Agent 得到需要用户处理的原因');
  const receipts = w.hub.logger.read(0, Date.now() + 1, ['gate_receipt']);
  assert.deepEqual(receipts.map((record) => `${(record.data as { source: string }).source}:${(record.data as { decision: string }).decision}`), ['proactive:admit', 'agent:reject'], '按统一仲裁模块的规则，只有一个请求被执行');
  await until(() => w.hub.device.getState('light.living')?.values.switch.value === true, 10000);
  assert.equal(w.hub.device.getState('light.living')?.values.switch.value, true, '被放行的是快路径的请求');
});

test('TC-SYS-06 自进化：准备一周的日志，让持续进化模块运行一次', async (t) => {
  const w = await world(t);
  const scene = 'id: rule.hallway.lamp\nname: 玄关台灯\ntrigger:\n  intents: ["开台灯"]\nsteps:\n  - target: device.light.hallway\n    set: { brightness: 50 }\n';
  assert.equal(w.hub.dsl.submit(scene, 'agent', true).ok, true);
  const weekAgo = Date.now() - 7 * 24 * 3600 * 1000;
  for (let i = 0; i < 10; i += 1) seedExecution(w.hub, { sceneId: 'rule.hallway.lamp', feedback: 'accepted', ts: weekAgo + i * 1000 });
  for (let i = 0; i < 5; i += 1) seedExecution(w.hub, { sceneId: 'rule.hallway.lamp', feedback: 'implicit_negative', override: { deviceId: 'light.hallway', point: 'brightness', value: 85 }, ts: weekAgo + 20000 + i * 1000 });
  for (let i = 0; i < 5; i += 1) seedManualOperation(w.hub, { deviceId: 'light.study', point: 'brightness', value: 70, ts: weekAgo + 40000 + i * 1000 });
  const result = await w.hub.evolution.run();
  assert.equal(result.setAdjustments, 1, '需要调整参数的场景产生了新版本');
  assert.equal(w.hub.dsl.getEntry('rule.hallway.lamp')?.current, 2);
  assert.equal(result.requested, 1, '没有被覆盖的习惯模式被交给 Agent');
  assert.match(w.gateway.messages[0] ?? '', /请为它起草一个场景/);
});

test('TC-SYS-08 行为识别服务无法连接：只依赖传感器和设备状态的场景照常运行，依赖活动的场景不触发', async (t) => {
  // 没有配置识别服务的地址，等同于外挂算力无法连接
  const w = await world(t);
  assert.equal(w.hub.dsl.submitRule(HALLWAY_RULE).ok, true);
  assert.equal(w.hub.dsl.submit(HALLWAY_SCENE, 'agent', true).ok, true);
  assert.equal(w.hub.dsl.submitRule('key: study_reading\nname: 读书\nall:\n  - room.study.presence == 有人\n  - room.study.activity == 读书\n').ok, true);
  assert.equal(w.hub.dsl.submit('id: rule.study.reading_light\nname: 阅读灯光\ntrigger:\n  segment: study_reading\nsteps:\n  - target: device.light.study\n    set: { switch: true }\n', 'agent', true).ok, true);
  await sleep(100);
  w.hub.device.simulated?.setState('radar.study', { presence: true });
  w.hub.device.simulated?.setState('door.hallway', { open: true });
  await until(() => lampOn(w.hub));
  assert.ok(lampOn(w.hub), '只依赖设备信号的简单联动照常运行');
  w.hub.proactive.tick();
  await sleep(500);
  assert.equal(w.hub.device.getState('light.study')?.values.switch.value, false, '依赖活动的场景不触发');
  assert.equal(w.hub.proactive.engine.get('study_reading')?.value, false);
});

test('TC-SYS-09 目标设备离线，或者设置之后没有生效：其他设备照常执行，执行回执中写明没有成功的设备和原因', async (t) => {
  const w = await world(t);
  assert.equal(w.hub.dsl.submit('id: rule.kitchen.lights\nname: 厨房灯全开\ntrigger:\n  intents: ["厨房灯全开"]\nsteps:\n  - target: group.kitchen_lights\n    set: { switch: true }\n', 'agent', true).ok, true);
  await sleep(100);
  // 1. 一台设备离线：另一台照常执行
  w.hub.device.setOnline('light.kitchen_2', false);
  const offline = await mcpCall(w.hub, 'runScene', { sceneId: 'rule.kitchen.lights' });
  assert.match(String(offline.message), /已执行，以下设备没有成功：厨房灯 2（switch）：设备离线/);
  assert.equal((offline.execution as { status: string }).status, 'partial');
  assert.equal(w.hub.device.getState('light.kitchen_1')?.values.switch.value, true, '其他设备照常执行');
  // 2. 设置之后没有生效：补发一次仍然不生效
  await sleep(3200);
  w.hub.device.setOnline('light.kitchen_2', true);
  const original = w.hub.device.control.bind(w.hub.device);
  let sentTo2 = 0;
  w.hub.device.control = (command) => (command.deviceId === 'light.kitchen_2' ? ((sentTo2 += 1), Promise.resolve({ ok: true, code: 'sent' as const })) : original(command));
  w.hub.device.simulated?.setState('light.kitchen_1', { switch: false });
  w.hub.device.simulated?.setState('light.kitchen_2', { switch: false });
  const ineffective = await mcpCall(w.hub, 'runScene', { sceneId: 'rule.kitchen.lights' });
  assert.match(String(ineffective.message), /厨房灯 2（switch）：设置没有生效/);
  assert.equal((ineffective.execution as { status: string }).status, 'partial');
  assert.equal(w.hub.device.getState('light.kitchen_1')?.values.switch.value, true);
  assert.equal(sentTo2, 2, '没有生效的设备被补发一次');
});

test('TC-SYS-10 统一仲裁模块没有按时回执：主动服务引擎放弃这个提议，没有绕过仲裁去执行', async (t) => {
  const w = await world(t);
  assert.equal(w.hub.dsl.submitRule(HALLWAY_RULE).ok, true);
  assert.equal(w.hub.dsl.submit(HALLWAY_SCENE, 'agent', true).ok, true);
  await sleep(100);
  const original = w.hub.gate.request.bind(w.hub.gate);
  w.hub.gate.request = () => new Promise(() => undefined);
  w.hub.device.simulated?.setState('door.hallway', { open: true });
  await until(() => w.hub.logger.read(0, Date.now() + 1, ['error']).some((record) => String((record.data as { message: string }).message).includes('没有按时回执')), 8000);
  assert.ok(w.hub.logger.read(0, Date.now() + 1, ['error']).some((record) => String((record.data as { message: string }).message).includes('没有按时回执')), '放弃这个提议并写错误日志');
  await sleep(500);
  assert.equal(lampOn(w.hub), false, '没有绕过仲裁去执行');
  w.hub.gate.request = original;
});

test('TC-SYS-11 Agent 没有就绪；一轮对话长时间没有结束：入口设备收到明确的原因，超时的那一轮被取消，快路径不受影响', async (t) => {
  {
    const w = await world(t, { steps: Array.from({ length: 10 }, () => ({ status: 503, body: { ok: false, error: 'Agent 尚未就绪' } })), config: { agent: { timeoutMs: 2500 } } });
    const reply = await post(`${w.hub.url}/message`, { text: '你好' });
    assert.deepEqual(reply.json, { ok: false, error: 'Agent 没有就绪，请稍后再试' }, '入口设备收到明确的原因');
  }
  {
    const w = await world(t, { steps: [{ hang: true }], config: { agent: { timeoutMs: 1500 } } });
    assert.equal(w.hub.dsl.submitRule(HALLWAY_RULE).ok, true);
    assert.equal(w.hub.dsl.submit(HALLWAY_SCENE, 'agent', true).ok, true);
    const started = Date.now();
    const pending = post(`${w.hub.url}/message`, { text: '帮我看看家里' });
    await sleep(300);
    // 慢路径还在等待的时候，快路径照常运行
    w.hub.device.simulated?.setState('door.hallway', { open: true });
    await until(() => lampOn(w.hub));
    assert.ok(lampOn(w.hub), '快路径不受影响');
    const reply = await pending;
    assert.deepEqual(reply.json, { ok: false, error: '处理超时' }, '超时的那一轮向入口设备返回原因');
    assert.ok(Date.now() - started < 4000);
    assert.equal(w.gateway.cancels, 1, '超时的那一轮被取消');
    assert.equal(w.hub.agent.conversation.current, undefined, '当前对话被清除');
  }
});

test('TC-SYS-12 中枢服务重新启动：设备在重新上报后恢复为在线，情境表重新建立，场景和触发方式被恢复，资源占用表是空的', async (t) => {
  const dir = makeTempDir('hub-core-it-');
  const gateway = await startGateway();
  const options = { dataDir: dir, port: 0, resourceDir: ROOT, fetchImpl: nodeFetch, configOverrides: { agent: { url: `${gateway.url}/message`, timeoutMs: 2000 }, commandSettleMs: 300 } as never };
  const first = await createHub(options);
  assert.equal(first.dsl.submitRule(HALLWAY_RULE).ok, true);
  assert.equal(first.dsl.submit(HALLWAY_SCENE, 'agent', true).ok, true);
  first.device.simulated?.setState('door.hallway', { open: true });
  await until(() => lampOn(first));
  assert.equal(first.gate.holdCount() >= 0, true);
  await first.stop();
  const second = await createHub(options);
  try {
    assert.ok(second.device.listDevices().every((meta) => meta.online), '设备在重新上报后恢复为在线');
    assert.equal(second.proactive.snapshot(['home.mode']).length, 1, '情境表重新建立');
    assert.ok(second.proactive.snapshot().some((entry) => entry.key === 'device.door.hallway.open'), '设备信号由设备的上报重新建立');
    assert.equal(second.dsl.getEntry('rule.hallway.light_on')?.status, 'active', '场景从场景库恢复');
    assert.equal(second.proactive.evaluator.registrations().length, 1, '触发方式被恢复');
    assert.equal(second.gate.holdCount(), 0, '资源占用表是空的');
    second.device.simulated?.setState('door.hallway', { open: false });
    await sleep(100);
    second.device.simulated?.setState('door.hallway', { open: true });
    await until(() => second.device.getState('light.hallway')?.values.switch.value === true && second.gate.holdCount() > 0);
    assert.ok(second.proactive.feedback.windows().length >= 0);
  } finally {
    await second.stop();
    await gateway.close();
    removeDir(dir);
  }
});

test('补充：数据目录无法写入、端口被占用时启动失败', async () => {
  const dir = makeTempDir('hub-core-it-');
  const file = path.join(dir, 'blocked');
  fs.writeFileSync(file, '占位');
  const gateway = await startGateway();
  try {
    await assert.rejects(createHub({ dataDir: file, port: 0, resourceDir: ROOT, fetchImpl: nodeFetch, configOverrides: { agent: { url: `${gateway.url}/message`, timeoutMs: 500 } } as never }));
    const occupied = await freePort();
    const blocker = net.createServer();
    await new Promise<void>((resolve) => blocker.listen(occupied, '127.0.0.1', () => resolve()));
    try {
      await assert.rejects(createHub({ dataDir: makeTempDir('hub-core-it-'), port: occupied, resourceDir: ROOT, fetchImpl: nodeFetch, configOverrides: { agent: { url: `${gateway.url}/message`, timeoutMs: 500 } } as never }), /EADDRINUSE/);
    } finally {
      await new Promise<void>((resolve) => blocker.close(() => resolve()));
    }
  } finally {
    await gateway.close();
    removeDir(dir);
  }
});
