// Agent 接入的单元测试：TC-AGT-01 至 TC-AGT-09、TC-AGT-11 至 TC-AGT-21（TC-AGT-10 需要真实的模型，见 tests/e2e）。
// TC-AGT-22 至 TC-AGT-24 是补充用例（OPHE-11）：会话空闲多久之后都能调用工具；不带会话编号的请求；客户端结束会话。
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { Client } from '@modelcontextprotocol/sdk/client/index.js';
import { StreamableHTTPClientTransport } from '@modelcontextprotocol/sdk/client/streamableHttp.js';
import { LATEST_PROTOCOL_VERSION } from '@modelcontextprotocol/sdk/types.js';
import type { Hub } from '../../src/main.ts';
import { createHub } from '../../src/main.ts';
import { placeAgentFiles, registerMcpServer, type ConfigLog, type PlaceResult, type RegisterResult } from '../../src/agent/agent-config.ts';
import { toolDefinitions } from '../../src/agent/tools.ts';
import { ROOT, advance, flush, makeTempDir, removeDir, resetTimersAfterEach, sleep, useFakeTime } from '../helpers/harness.ts';
import { startGateway, type GatewayStub } from '../helpers/gateway-stub.ts';
import { replyJson, startJsonStub, startStub } from '../helpers/http-stub.ts';
import { nodeFetch } from '../helpers/node-fetch.ts';

resetTimersAfterEach();

interface Mcp {
  call(name: string, args?: Record<string, unknown>): Promise<{ isError?: boolean; json: Record<string, unknown> }>;
  list(): Promise<{ name: string; description: string; inputSchema: Record<string, unknown> }[]>;
  /** 服务端分配的会话编号 */
  sessionId: string | undefined;
  /** 用 DELETE 请求结束会话 */
  terminate(): Promise<void>;
  close(): Promise<void>;
}

/** 用官方的 MCP 客户端连接 /mcp */
async function connect(hub: Hub): Promise<Mcp> {
  const client = new Client({ name: 'hub-core-test', version: '1.0.0' });
  const transport = new StreamableHTTPClientTransport(new URL(`${hub.url}/mcp`));
  await client.connect(transport);
  return {
    call: async (name, args) => {
      const result = await client.callTool({ name, arguments: args ?? {} });
      const text = (result.content as { type: string; text: string }[]).find((item) => item.type === 'text')?.text ?? '';
      return { isError: result.isError === true, json: JSON.parse(text) as Record<string, unknown> };
    },
    list: async () => (await client.listTools()).tools.map((tool) => ({ name: tool.name, description: tool.description ?? '', inputSchema: tool.inputSchema as Record<string, unknown> })),
    get sessionId() {
      return transport.sessionId;
    },
    terminate: () => transport.terminateSession(),
    close: () => client.close(),
  };
}

const silent: ConfigLog = { info: () => undefined, warn: () => undefined, error: () => undefined };

interface World {
  hub: Hub;
  gateway: GatewayStub;
  dir: string;
}

interface WorldOptions {
  steps?: GatewayStub['steps'];
  config?: Record<string, unknown>;
  configDir?: string;
  workdir?: string;
}

/** 启动中枢服务和网关替身（随机端口）。没有用 MCP 客户端连接：替换了计时器的测试不能使用 fetch */
async function startWorld(t: { after(fn: () => unknown): void }, options: WorldOptions = {}): Promise<World> {
  const dir = makeTempDir();
  const gateway = await startGateway(options.steps);
  const hub = await createHub({
    dataDir: dir,
    port: 0,
    resourceDir: ROOT,
    fetchImpl: nodeFetch,
    configDir: options.configDir,
    workdir: options.workdir,
    configOverrides: { ...options.config, agent: { url: `${gateway.url}/message`, timeoutMs: 6000, ...((options.config?.agent as Record<string, unknown> | undefined) ?? {}) } } as never,
  });
  t.after(async () => {
    await hub.stop();
    await gateway.close();
    removeDir(dir);
  });
  return { hub, gateway, dir };
}

/** 启动中枢服务、网关替身，并用官方的 MCP 客户端连接 /mcp */
async function world(t: { after(fn: () => unknown): void }, options: WorldOptions = {}): Promise<World & { mcp: Mcp }> {
  const base = await startWorld(t, options);
  const mcp = await connect(base.hub);
  t.after(() => mcp.close());
  return { ...base, mcp };
}

/** 不经过 MCP 客户端时，/mcp 的响应 */
interface RawResponse {
  status: number;
  /** 响应头中的会话编号 */
  sessionId?: string;
  body: { result?: { tools?: unknown[]; serverInfo?: { name: string }; content?: { type: string; text: string }[]; isError?: boolean }; error?: { message?: string } };
}

/**
 * 直接向 /mcp 发一个请求，不经过 MCP 客户端，会话编号由调用方通过请求头给出。
 * 基于 node:http，不使用 JS 层的定时器，替换了计时器的测试中也可以使用。
 */
function mcpRequest(url: string, method: 'GET' | 'POST' | 'DELETE', body?: unknown, headers: Record<string, string> = {}): Promise<RawResponse> {
  return new Promise((resolve, reject) => {
    const request = http.request(
      url,
      {
        method,
        agent: false,
        // 协议要求 POST 请求同时声明接受这两种类型
        headers: { accept: 'application/json, text/event-stream', 'content-type': 'application/json', ...headers },
      },
      (response) => {
        const chunks: Buffer[] = [];
        response.on('data', (chunk: Buffer) => chunks.push(chunk));
        response.on('end', () => {
          const text = Buffer.concat(chunks).toString('utf8');
          const id = response.headers['mcp-session-id'];
          resolve({ status: response.statusCode ?? 0, sessionId: Array.isArray(id) ? id[0] : id, body: text ? (JSON.parse(text) as RawResponse['body']) : {} });
        });
        response.on('error', reject);
      },
    );
    request.on('error', reject);
    request.end(body === undefined ? undefined : JSON.stringify(body));
  });
}

let rawId = 0;

/** 直接调用一个工具，返回 HTTP 状态码和工具的结果文字 */
async function callRaw(url: string, sessionId: string, name: string, args: Record<string, unknown>): Promise<{ status: number; isError?: boolean; outcome: Record<string, unknown> }> {
  const response = await mcpRequest(url, 'POST', { jsonrpc: '2.0', id: (rawId += 1), method: 'tools/call', params: { name, arguments: args } }, { 'mcp-session-id': sessionId });
  const content = response.body.result?.content ?? [];
  return { status: response.status, isError: response.body.result?.isError, outcome: JSON.parse(content.find((item) => item.type === 'text')?.text ?? 'null') as Record<string, unknown> };
}

async function post(url: string, body: unknown): Promise<{ status: number; json: Record<string, unknown> }> {
  const response = await fetch(url, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(body) });
  return { status: response.status, json: (await response.json()) as Record<string, unknown> };
}

const OWNER_PANEL = { source: 'panel', memberId: 'owner' };
const HALLWAY_RULE = 'key: hallway_door_open\nname: 玄关门开着\nall:\n  - device.door.hallway.open == true\n';
const HALLWAY_SCENE = 'id: rule.hallway.light_on\nname: 门开灯亮\ntrigger:\n  segment: hallway_door_open\nsteps:\n  - target: device.light.hallway\n    set: { switch: true }\n';

test('TC-AGT-01 登记 MCP 服务器：首次启动、再次启动、地址不对、文件不存在、核对不通过', () => {
  const dir = makeTempDir();
  const file = path.join(dir, 'setting.json');
  const entry = { id: 'smarthub', name: 'smarthub', transport: 'streamableHttp', url: 'http://127.0.0.1:8767/mcp', enabled: true };
  // 1. 首次启动：setting.json 中有其他内容，但没有我们的条目
  const original = { locale: 'zh-CN', providers: [{ name: 'p', api_key: 'secret-placeholder' }], models: [] };
  fs.writeFileSync(file, JSON.stringify(original, null, 2));
  const first = registerMcpServer(dir, 8767, silent);
  assert.equal(first.changed, true);
  const after = JSON.parse(fs.readFileSync(file, 'utf8')) as Record<string, unknown>;
  assert.deepEqual((after.applications as { mcpmgr: { servers: unknown[] } }).mcpmgr.servers, [entry], '条目被加入');
  assert.equal(after.locale, original.locale);
  assert.deepEqual(after.providers, original.providers, '其他内容不变');
  assert.equal(fs.existsSync(`${file}.bak`), true, '备份文件存在');
  // 2. 再次启动：文件没有被修改。OpenDesk 回写时会给我们的条目补上取默认值的字段，这不算是差别
  fs.writeFileSync(file, JSON.stringify({ ...original, applications: { mcpmgr: { servers: [{ ...entry, args: [], env: {}, headers: {} }] } } }, null, 2));
  const before = fs.readFileSync(file, 'utf8');
  const second = registerMcpServer(dir, 8767, silent);
  assert.equal(second.changed, false);
  assert.equal(fs.readFileSync(file, 'utf8'), before, '再次启动时文件没有被修改');
  // 3. 已有的条目中地址不对：被改正
  fs.writeFileSync(file, JSON.stringify({ ...original, applications: { mcpmgr: { servers: [{ ...entry, url: 'http://127.0.0.1:9999/mcp', enabled: false }] } } }));
  const fixed = registerMcpServer(dir, 8767, silent);
  assert.equal(fixed.changed, true);
  assert.deepEqual(JSON.parse(fs.readFileSync(file, 'utf8')).applications, { mcpmgr: { servers: [entry] } }, '地址不对时被改正');
  // 4. setting.json 不存在：新建文件，只写入这一项
  fs.rmSync(file);
  fs.rmSync(`${file}.bak`);
  const created = registerMcpServer(dir, 8767, silent);
  assert.equal(created.changed, true);
  assert.deepEqual(JSON.parse(fs.readFileSync(file, 'utf8')), { applications: { mcpmgr: { servers: [entry] } } });
  assert.equal(fs.existsSync(`${file}.bak`), false, '原来没有文件时不产生备份');
  // 5. 写完后核对不通过：用备份恢复原文件
  fs.writeFileSync(file, JSON.stringify(original));
  const failed = registerMcpServer(dir, 8767, silent, { afterWrite: () => fs.writeFileSync(file, '{"broken"') });
  assert.equal(failed.ok, false);
  assert.equal((failed as RegisterResult).ok ? '' : failed.code, 'verify_failed');
  assert.deepEqual(JSON.parse(fs.readFileSync(file, 'utf8')), original, '核对不通过时用备份恢复原文件');
  // 原文件无法解析时不改动它
  fs.writeFileSync(file, '{broken');
  assert.equal(registerMcpServer(dir, 8767, silent).ok, false);
  assert.equal(fs.readFileSync(file, 'utf8'), '{broken');
  removeDir(dir);
});

test('TC-AGT-02 技能文件和角色说明：首次启动时写入，内容相同时不写入，内容变化后重新写入', async (t) => {
  const configDir = path.join(makeTempDir(), 'cfg');
  const workdir = path.join(makeTempDir(), 'work');
  const source = path.join(makeTempDir(), 'agent-files');
  fs.mkdirSync(path.join(source, 'scene-dsl'), { recursive: true });
  fs.writeFileSync(path.join(source, 'AGENTS.md'), '角色说明 v1');
  fs.writeFileSync(path.join(source, 'scene-dsl', 'SKILL.md'), '---\nname: scene-dsl\n---\n技能 v1');
  t.after(() => {
    removeDir(configDir);
    removeDir(workdir);
    removeDir(source);
  });
  const skillTarget = path.join(configDir, 'apps', 'skills', 'resources', 'scene-dsl', 'SKILL.md');
  const first = placeAgentFiles({ sourceDir: source, configDir, workdir }, silent);
  assert.deepEqual(first, { skill: 'written', agents: 'written' }, '首次启动时写入');
  assert.equal(fs.readFileSync(skillTarget, 'utf8'), fs.readFileSync(path.join(source, 'scene-dsl', 'SKILL.md'), 'utf8'));
  assert.equal(fs.readFileSync(path.join(workdir, 'AGENTS.md'), 'utf8'), '角色说明 v1');
  const mtime = fs.statSync(skillTarget).mtimeMs;
  await sleep(20);
  const again = placeAgentFiles({ sourceDir: source, configDir, workdir }, silent);
  assert.deepEqual(again, { skill: 'same', agents: 'same' }, '内容相同时不写入');
  assert.equal(fs.statSync(skillTarget).mtimeMs, mtime);
  fs.writeFileSync(path.join(source, 'scene-dsl', 'SKILL.md'), '---\nname: scene-dsl\n---\n技能 v2');
  const changed = placeAgentFiles({ sourceDir: source, configDir, workdir }, silent);
  assert.equal(changed.skill, 'written', '内容变化后重新写入');
  assert.equal(fs.readFileSync(skillTarget, 'utf8'), fs.readFileSync(path.join(source, 'scene-dsl', 'SKILL.md'), 'utf8'), '内容与本项目中的文件相同');
  const skipped: Record<string, PlaceResult> = placeAgentFiles({ sourceDir: source }, silent);
  assert.deepEqual(skipped, { skill: 'skipped', agents: 'skipped' }, '没有给出目录时不放置');
  // 写入失败时报告 failed，不抛出
  fs.rmSync(configDir, { recursive: true, force: true });
  fs.writeFileSync(configDir, '占位');
  const failed = placeAgentFiles({ sourceDir: source, configDir, workdir }, silent);
  assert.equal(failed.skill, 'failed');
});

test('TC-AGT-03 六个查询工具返回的内容与各模块的接口一致', async (t) => {
  const w = await world(t);
  const hub = w.hub;
  const devices = (await w.mcp.call('listDevices')).json.devices as { deviceId: string }[];
  assert.deepEqual(devices.map((device) => device.deviceId).sort(), hub.device.listDevices().map((meta) => meta.deviceId).sort());
  const study = (await w.mcp.call('listDevices', { room: 'study' })).json.devices as { room: string }[];
  assert.ok(study.length > 0 && study.every((device) => device.room === 'study'), '可以按房间过滤');
  assert.deepEqual((await w.mcp.call('listGroups')).json.groups, JSON.parse(JSON.stringify(hub.device.listGroups())));
  const states = (await w.mcp.call('getDeviceState', { deviceIds: ['light.study', 'radar.study'] })).json.states as { deviceId: string; values: Record<string, unknown> }[];
  assert.deepEqual(states[1].values, { presence: false });
  assert.equal(((await w.mcp.call("getSituation")).json.signals as unknown[]).length, hub.proactive.snapshot().length);
  assert.deepEqual(((await w.mcp.call('getSituation', { keys: ['home.mode'] })).json.signals as { key: string }[]).map((signal) => signal.key), ['home.mode']);
  hub.proactive.setMemberRoom('owner', 'study');
  const withContext = (await w.mcp.call('getSituation', { keys: ['member.owner.room'] })).json.signals as { key: string; context?: Record<string, unknown> }[];
  assert.deepEqual(withContext[0]?.context, { room: 'study', memberId: 'owner' }, 'getSituation 返回信号的上下文');
  assert.deepEqual((await w.mcp.call('listScenes')).json.scenes, []);
  assert.equal((await w.mcp.call('saveRule', { rule: HALLWAY_RULE })).json.ok, true);
  const saved = await w.mcp.call('saveScene', { dsl: HALLWAY_SCENE });
  assert.equal(saved.json.ok, true, String(saved.json.message));
  assert.equal(((await w.mcp.call("listScenes")).json.scenes as unknown[]).length, hub.dsl.list().length);
  const scene = await w.mcp.call('getScene', { sceneId: 'rule.hallway.light_on' });
  const stored = hub.dsl.get('rule.hallway.light_on', 1);
  assert.equal(scene.json.dsl, stored.ok ? stored.dsl : '');
});

test('TC-AGT-04 工具的参数中没有成员标识；对话进行中时请求的成员标识是这轮对话的成员，没有对话时是 guest', async (t) => {
  for (const definition of toolDefinitions()) {
    assert.ok(!Object.hasOwn(definition.inputSchema.properties as object, 'memberId'), `${definition.name} 的参数中没有成员标识`);
    assert.equal(definition.inputSchema.additionalProperties, false, `${definition.name} 不接受未定义的参数`);
  }
  const w = await world(t, { steps: [{ hang: true }, { hang: true }] });
  const seen: string[] = [];
  const original = w.hub.gate.request.bind(w.hub.gate);
  w.hub.gate.request = async (request) => {
    seen.push(`${request.source}:${request.memberId ?? '-'}`);
    return original(request);
  };
  // 没有对话时调用工具：成员是 guest
  await w.mcp.call('controlDevice', { deviceId: 'light.hallway', set: { switch: true } });
  await sleep(200);
  assert.equal(seen.at(-1), 'agent:guest');
  // 一轮对话进行中：成员是入口设备识别出的成员
  const first = post(`${w.hub.url}/message`, { text: '开灯', identity: { source: 'panel', memberId: 'owner' } });
  await sleep(200);
  await w.mcp.call('controlDevice', { deviceId: 'light.hallway', set: { switch: true } });
  await sleep(200);
  assert.equal(seen.at(-1), 'agent:owner');
  w.gateway.release();
  assert.equal((await first).json.ok, true);
  const second = post(`${w.hub.url}/message`, { text: '再开一次' });
  await sleep(200);
  w.gateway.release();
  await second;
  // 对话结束之后：没有进行中的对话，按 guest 处理
  await w.mcp.call('controlDevice', { deviceId: 'light.hallway', set: { switch: true } });
  await sleep(200);
  assert.equal(seen.at(-1), 'agent:guest');
});

test('TC-AGT-05 入口提交的身份信息中带有房间时，主动服务引擎中写入了这位成员在这个房间的位置', async (t) => {
  const w = await world(t, { steps: [{ hang: true }] });
  const pending = post(`${w.hub.url}/message`, { text: '你好', identity: { source: 'voice', voiceprint: 'none', confidence: 0.1, room: 'study' } });
  await sleep(200);
  assert.equal(w.hub.proactive.snapshot(['member.guest.room'])[0]?.value, 'study', '识别不出成员时是 guest，位置仍然写入');
  w.gateway.release();
  await pending;
});

test('TC-AGT-06 前一轮对话还没有结束时提交第二轮：前一轮结束后才开始后一轮', async (t) => {
  const w = await world(t, { steps: [{ hang: true }] });
  const first = post(`${w.hub.url}/message`, { text: '第一句' });
  await sleep(200);
  const second = post(`${w.hub.url}/message`, { text: '第二句' });
  await sleep(200);
  assert.deepEqual(w.gateway.messages, ['第一句'], '第二轮还在排队');
  assert.equal(w.hub.agent.conversation.queueLength(), 1);
  w.gateway.release('第一句的回复');
  const firstReply = await first;
  assert.equal(firstReply.json.reply, '第一句的回复', '前一轮结束后，入口设备收到它的回复');
  await sleep(200);
  assert.deepEqual(w.gateway.messages, ['第一句', '第二句'], '前一轮结束后才开始后一轮');
  const secondReply = await second;
  assert.equal(secondReply.json.reply, '好的');
});

test('TC-AGT-07 调用设置设备的工具：仲裁请求的各字段与 05 §5.1 的规定一致，工具返回执行回执的文字说明', async (t) => {
  const w = await world(t);
  const requests: unknown[] = [];
  const original = w.hub.gate.request.bind(w.hub.gate);
  w.hub.gate.request = async (request) => {
    requests.push(JSON.parse(JSON.stringify(request)));
    return original(request);
  };
  const result = await w.mcp.call('controlDevice', { deviceId: 'light.hallway', set: { switch: true, brightness: 60 } });
  assert.deepEqual(requests, [
    {
      requestId: 'req-1',
      source: 'agent',
      memberId: 'guest',
      urgency: 'convenience',
      notify: 'none',
      commands: [{ deviceId: 'light.hallway', points: ['switch', 'brightness'], set: { switch: true, brightness: 60 } }],
      irreversible: false,
      touchesPrivacy: false,
      confirmed: false,
    },
  ]);
  assert.equal(result.json.ok, true);
  assert.equal(result.json.message, '已执行', '执行在等待时间之内结束，返回执行回执的文字说明');
  assert.equal(w.hub.device.getState('light.hallway')?.values.switch.value, true, '灯被打开');
});

test('TC-AGT-08 执行的时间超过等待时间：工具返回“已开始执行”和请求编号，之后用这个编号能查到执行回执', async (t) => {
  const w = await world(t, { config: { actionWaitMs: 300, commandSettleMs: 1200 } });
  const started = await w.mcp.call('controlDevice', { deviceId: 'light.hallway', set: { switch: true } });
  assert.equal(started.json.ok, true);
  assert.equal(started.json.code, 'started');
  assert.match(String(started.json.message), /已开始执行/);
  const requestId = String(started.json.requestId);
  assert.equal((await w.mcp.call('getActionResult', { requestId })).json.message, '仍在执行');
  await sleep(2500);
  const done = await w.mcp.call('getActionResult', { requestId });
  assert.equal(done.json.message, '已执行', '之后用这个编号查询，能得到执行回执');
  assert.equal((done.json.execution as { status: string }).status, 'succeeded');
  assert.equal((await w.mcp.call('getActionResult', { requestId: 'req-unknown' })).json.message, '没有找到这次执行');
});

test('TC-AGT-09 仲裁返回要求确认和冲突持平时工具不执行；带上用户确认重新调用后放行', async (t) => {
  const w = await world(t, { steps: [{ hang: true }, { hang: true }] });
  const pending = post(`${w.hub.url}/message`, { text: '开锁', identity: OWNER_PANEL });
  await sleep(200);
  // 不可逆的功能点：要求用户确认
  const unlock = async (confirmed: boolean): Promise<Record<string, unknown>> => (await w.mcp.call('controlDevice', { deviceId: 'lock.front', set: { locked: false }, ...(confirmed ? { confirmed: true } : {}) })).json;
  const first = await unlock(false);
  assert.equal(first.ok, false);
  assert.equal(first.needsUser, true);
  assert.match(String(first.message), /不可逆/);
  assert.equal(w.hub.device.getState('lock.front')?.values.locked.value, false, '工具不执行');
  const second = await unlock(true);
  assert.equal(second.message, '已执行', '所有者确认后放行');
  w.gateway.release();
  await pending;

  // 冲突持平：先放行一个争用同一功能点的请求，再从工具发起得分相同的请求
  await sleep(2000);
  const hold = await w.hub.gate.request({ source: 'agent', memberId: 'owner', urgency: 'convenience', notify: 'none', commands: [{ deviceId: 'light.living', points: ['switch'], set: { switch: true } }], irreversible: false, touchesPrivacy: false, confirmed: true });
  assert.equal(hold.decision, 'admit');
  // 访客（权重 1）的请求得分低于所有者（权重 4）的请求的一半：被拒绝，不是持平
  const lower = await w.mcp.call('controlDevice', { deviceId: 'light.living', set: { switch: true } });
  assert.equal(lower.json.reason, 'conflict_lower');
  const secondTurn = post(`${w.hub.url}/message`, { text: '开客厅灯', identity: OWNER_PANEL });
  await sleep(200);
  // 所有者的请求与已有的占用得分相同：持平
  const tie = await w.mcp.call('controlDevice', { deviceId: 'light.living', set: { switch: true } });
  assert.equal(tie.json.ok, false);
  assert.equal(tie.json.reason, 'conflict_tie');
  assert.equal(tie.json.needsUser, true);
  const confirmed = await w.mcp.call('controlDevice', { deviceId: 'light.living', set: { switch: true }, confirmed: true });
  assert.equal(confirmed.json.ok, true, '带上用户确认重新调用后放行');
  w.gateway.release();
  await secondTurn;
});

test('TC-AGT-11 提交场景时用户没有确认：场景是草稿状态，没有登记触发方式，不能执行', async (t) => {
  const w = await world(t);
  assert.equal((await w.mcp.call('saveRule', { rule: HALLWAY_RULE })).json.ok, true);
  const saved = await w.mcp.call('saveScene', { dsl: HALLWAY_SCENE });
  assert.equal(saved.json.ok, true);
  assert.equal(saved.json.status, 'draft');
  assert.equal(w.hub.proactive.evaluator.registrations().length, 0, '没有登记触发方式');
  const run = await w.mcp.call('runScene', { sceneId: 'rule.hallway.light_on' });
  assert.equal(run.json.ok, false);
  assert.equal(run.json.code, 'scene_inactive');
  assert.equal(run.json.message, '场景尚未生效');
  w.hub.device.simulated?.setState('door.hallway', { open: true });
  await sleep(100);
  assert.equal(w.hub.device.getState('light.hallway')?.values.switch.value, false, '草稿不能执行');
});

test('TC-AGT-12 让一个草稿生效；让一个场景下线', async (t) => {
  const w = await world(t);
  await w.mcp.call('saveRule', { rule: HALLWAY_RULE });
  await w.mcp.call('saveScene', { dsl: HALLWAY_SCENE });
  const activated = await w.mcp.call('activateScene', { sceneId: 'rule.hallway.light_on' });
  assert.equal(activated.json.ok, true);
  assert.equal(w.hub.proactive.evaluator.registrations().length, 1, '生效后登记触发方式');
  w.hub.device.simulated?.setState('door.hallway', { open: true });
  await sleep(2200);
  assert.equal(w.hub.device.getState('light.hallway')?.values.switch.value, true, '生效后场景可以执行');
  assert.equal((await w.mcp.call('retireScene', { sceneId: 'rule.hallway.light_on' })).json.ok, true);
  assert.equal(w.hub.proactive.evaluator.registrations().length, 0, '下线后触发方式被注销');
  assert.equal((await w.mcp.call('runScene', { sceneId: 'rule.hallway.light_on' })).json.code, 'scene_inactive');
});

test('TC-AGT-13 用同一个场景标识再次提交场景：版本号比原来大 1', async (t) => {
  const w = await world(t);
  await w.mcp.call('saveRule', { rule: HALLWAY_RULE });
  const first = await w.mcp.call('saveScene', { dsl: HALLWAY_SCENE });
  const second = await w.mcp.call('saveScene', { dsl: HALLWAY_SCENE.replace('switch: true', 'switch: false') });
  assert.equal(second.json.version, Number(first.json.version) + 1);
  assert.equal(second.json.sceneId, first.json.sceneId);
});

test('TC-AGT-14 提交一个规则信号的定义，然后在场景中引用它', async (t) => {
  const w = await world(t);
  const rule = await w.mcp.call('saveRule', { rule: 'key: study_dim\nname: 书房光线偏暗\nall:\n  - room.study.illuminance < 100\n' });
  assert.equal(rule.json.ok, true);
  assert.equal(w.hub.dsl.getRule('study_dim')?.name, '书房光线偏暗', '定义被保存');
  const scene = await w.mcp.call('saveScene', { dsl: 'id: rule.study.dim_light\nname: 光线暗时开灯\ntrigger:\n  segment: study_dim\nsteps:\n  - target: device.light.study\n    set: { switch: true }\n' });
  assert.equal(scene.json.ok, true, '场景的静态检查通过');
  const bad = await w.mcp.call('saveScene', { dsl: 'id: rule.study.bad\nname: 引用不存在的分段\ntrigger:\n  segment: no_such_rule\nsteps:\n  - target: device.light.study\n    set: { switch: true }\n' });
  assert.equal(bad.json.code, 'static_check_failed');
  assert.equal((bad.json.errors as { code: string }[])[0].code, 'unknown_signal');
});

test('TC-AGT-15 调用发出通知的工具：统一仲裁模块没有收到请求，通知被直接发送', async (t) => {
  const w = await world(t);
  const notify = await startJsonStub(200, { ok: true });
  t.after(() => notify.close());
  w.hub.config.voice.url = `${notify.url}/tts`;
  w.hub.config.push.url = `${notify.url}/push`;
  const requests: unknown[] = [];
  const original = w.hub.gate.request.bind(w.hub.gate);
  w.hub.gate.request = async (request) => {
    requests.push(request);
    return original(request);
  };
  const tts = await w.mcp.call('notify', { text: '有人在门口', channel: 'tts' });
  assert.equal(tts.json.ok, true);
  const app = await w.mcp.call('notify', { text: '有人按门铃', channel: 'app' });
  assert.equal(app.json.ok, true);
  assert.equal(requests.length, 0, '统一仲裁模块没有收到请求');
  assert.deepEqual(notify.requests.map((request) => request.json), [{ text: '有人在门口' }, { text: '有人按门铃' }], '通知被直接发送');
});

test('TC-AGT-16 在一轮对话中调用记录反馈的工具：写入一条带有这轮对话成员标识的显式反馈日志', async (t) => {
  const w = await world(t, { steps: [{ hang: true }] });
  const pending = post(`${w.hub.url}/message`, { text: '太亮了', identity: { source: 'app', appAccount: 'nobody' } });
  await sleep(200);
  const recorded = await w.mcp.call('recordFeedback', { text: '太亮了', sentiment: 'negative', room: 'living' });
  assert.equal(recorded.json.ok, true);
  w.gateway.release();
  await pending;
  const records = w.hub.logger.read(0, Date.now() + 1, ['feedback_explicit']);
  assert.equal(records.length, 1);
  assert.equal(records[0].memberId, 'guest');
  assert.equal((records[0].data as { sentiment: string }).sentiment, 'negative');
});

test('TC-AGT-17 getRecentActions 只返回最近 24 小时的记录；指定房间时只返回与这个房间有关的记录', async (t) => {
  const w = await world(t);
  const now = Date.now();
  w.hub.logger.append({ t: now - 25 * 3600 * 1000, kind: 'proposal', module: 'proactive', data: { proposalId: 'old', evidence: { 'room.kitchen.presence == 有人': {} } } });
  w.hub.logger.append({ t: now - 1000, kind: 'proposal', module: 'proactive', data: { proposalId: 'new-kitchen', evidence: { 'room.kitchen.presence': {} } } });
  w.hub.logger.append({ t: now - 500, kind: 'execution', module: 'dsl', data: { requestId: 'req-1', rooms: ['hallway'] } });
  w.hub.logger.append({ t: now - 400, kind: 'situation_write', module: 'proactive', data: { key: 'x' } });
  const all = (await w.mcp.call('getRecentActions')).json.actions as { proposalId?: string; requestId?: string }[];
  assert.equal(all.length, 2, '只返回最近 24 小时内类型为 proposal、gate_receipt、execution 的记录');
  assert.equal(all.some((action) => action.proposalId === 'old'), false);
  assert.equal(all[0].requestId, 'req-1', '按时间倒序');
  const kitchen = (await w.mcp.call('getRecentActions', { room: 'kitchen' })).json.actions as { proposalId?: string }[];
  assert.deepEqual(kitchen.map((action) => action.proposalId), ['new-kitchen'], '只返回触发依据中带有该房间信号的记录');
  const hallway = (await w.mcp.call('getRecentActions', { room: 'hallway' })).json.actions as { requestId?: string }[];
  assert.deepEqual(hallway.map((action) => action.requestId), ['req-1']);
  assert.equal(((await w.mcp.call('getRecentActions', { limit: 1 })).json.actions as unknown[]).length, 1);
});

test('TC-AGT-18 网关返回 409、503，超过等待时间不回复，返回其他错误', async (t) => {
  // 409：每 2 秒重试一次，等待时间用完后返回 busy
  {
    const w = await world(t, { steps: Array.from({ length: 5 }, () => ({ status: 409, body: { ok: false, error: 'Agent 正在处理上一条消息' } })), config: { agent: { timeoutMs: 3500 } } });
    const started = Date.now();
    const reply = await post(`${w.hub.url}/message`, { text: '你好' });
    assert.equal(reply.status, 200);
    assert.deepEqual(reply.json, { ok: false, error: 'Agent 正忙，请稍后再试' });
    assert.ok(Date.now() - started >= 2000, '重试过');
    assert.ok(w.gateway.messages.length >= 2, '每 2 秒重试一次');
    assert.ok(w.gateway.messages.length <= 2, `等待时间用完后不再重试（实际 ${w.gateway.messages.length} 次）`);
  }
  // 503：直到等待时间用完，Agent 都没有就绪
  {
    const w = await world(t, { steps: Array.from({ length: 5 }, () => ({ status: 503, body: { ok: false, error: 'Agent 尚未就绪' } })), config: { agent: { timeoutMs: 3500 } } });
    const reply = await post(`${w.hub.url}/message`, { text: '你好' });
    assert.deepEqual(reply.json, { ok: false, error: 'Agent 没有就绪，请稍后再试' });
    assert.equal(w.gateway.messages.length, 2);
  }
  // 超过等待时间也不回复：调用取消接口，返回 timeout
  {
    const w = await world(t, { steps: [{ hang: true }], config: { agent: { timeoutMs: 1500 } } });
    const reply = await post(`${w.hub.url}/message`, { text: '你好' });
    assert.deepEqual(reply.json, { ok: false, error: '处理超时' });
    assert.equal(w.gateway.cancels, 1, '超时时调用了取消接口');
  }
  // 其他错误：failed
  {
    const w = await world(t, { steps: [{ status: 502, body: { ok: false, error: 'Agent 回答出错' } }] });
    const reply = await post(`${w.hub.url}/message`, { text: '你好' });
    assert.deepEqual(reply.json, { ok: false, error: 'Agent 服务暂时无法处理' });
    assert.equal(w.gateway.messages.length, 1, '其他错误不重试');
  }
  // 409 之后恢复正常：重试后得到回复
  {
    const w = await world(t, { steps: [{ status: 409, body: {} }] });
    const reply = await post(`${w.hub.url}/message`, { text: '你好' });
    assert.equal(reply.json.reply, '好的');
  }
});

test('TC-AGT-19 一轮对话进行中，另有一轮在排队，此时调用取消接口：进行中的这一轮被取消，排队的那一轮继续处理', async (t) => {
  const w = await world(t, { steps: [{ hang: true }] });
  const first = post(`${w.hub.url}/message`, { text: '第一句' });
  await sleep(200);
  const second = post(`${w.hub.url}/message`, { text: '第二句' });
  await sleep(200);
  const cancel = await post(`${w.hub.url}/cancel`, {});
  assert.deepEqual(cancel.json, { ok: true });
  const firstReply = await first;
  assert.deepEqual(firstReply.json, { ok: false, error: '已取消' }, '进行中的这一轮被取消，它的调用方得到已取消的结果');
  assert.equal(w.gateway.cancels, 1);
  const secondReply = await second;
  assert.deepEqual(secondReply.json, { ok: true, reply: '好的' }, '排队的那一轮继续处理');
  assert.deepEqual(w.gateway.messages, ['第一句', '第二句']);
  // 没有进行中的对话时调用取消接口：不做任何事，照样返回成功
  assert.deepEqual((await post(`${w.hub.url}/cancel`, {})).json, { ok: true });
});

test('TC-AGT-20 用官方的 MCP 客户端连接 /mcp', async (t) => {
  const w = await world(t);
  const tools = await w.mcp.list();
  assert.equal(tools.length, 16, '列出 16 个工具');
  assert.deepEqual(
    tools.map((tool) => tool.name).sort(),
    ['activateScene', 'controlDevice', 'getActionResult', 'getDeviceState', 'getRecentActions', 'getScene', 'getSituation', 'listDevices', 'listGroups', 'listScenes', 'notify', 'recordFeedback', 'retireScene', 'runScene', 'saveRule', 'saveScene'],
  );
  // Agent（OpenDesk）看到的工具名是 smarthub__<工具名>；按 OpenDesk 的口径计算全部工具定义的长度
  const size = tools.reduce((sum, tool) => sum + JSON.stringify({ name: `smarthub__${tool.name}`, description: `[MCP: smarthub] ${tool.description}`, params: { ...tool.inputSchema, properties: { ...(tool.inputSchema.properties as object), description: { type: 'string', description: '本次调用的目的' } }, required: [...((tool.inputSchema.required as string[] | undefined) ?? []), 'description'] } }).length, 0);
  assert.ok(size <= 16000, `16 个工具定义的长度合计 ${size}，不超过 16,000 个字符`);
  const result = await w.mcp.call('getDeviceState', { deviceIds: ['light.study'], description: '查询台灯的状态' });
  assert.equal(result.isError, false);
  assert.equal(result.json.ok, true, '调用成功时结果是 JSON 文本');
  // 多余的 description 字段不影响调用
  assert.equal((result.json.states as { deviceId: string }[])[0].deviceId, 'light.study');
  await assert.rejects(w.mcp.call('noSuchTool', {}), '不存在的工具返回错误');
  const invalid = await w.mcp.call('controlDevice', { deviceId: 'light.study' });
  assert.equal(invalid.isError, true, '不符合定义的参数返回错误');
  assert.match(String(invalid.json.message), /缺少必填的参数 set/);
  const wrongType = await w.mcp.call('notify', { text: 'x', channel: 'sms' });
  assert.equal(wrongType.isError, true);
});

test('TC-AGT-21 调用工具时在参数中额外传入成员标识：调用被拒绝，请求中的成员标识仍然是当前对话的成员', async (t) => {
  const w = await world(t, { steps: [{ hang: true }] });
  const pending = post(`${w.hub.url}/message`, { text: '开灯', identity: OWNER_PANEL });
  await sleep(200);
  const rejected = await w.mcp.call('controlDevice', { deviceId: 'light.hallway', set: { switch: true }, memberId: 'guest' });
  assert.equal(rejected.isError, true, '参数不符合定义，调用被拒绝');
  assert.match(String(rejected.json.message), /没有定义的参数 memberId/);
  const ok = await w.mcp.call('controlDevice', { deviceId: 'light.hallway', set: { switch: true } });
  assert.equal(ok.json.ok, true);
  const receipts = w.hub.logger.read(0, Date.now() + 1, ['gate_receipt']);
  assert.equal(receipts[0].memberId, 'owner', '请求中的成员标识仍然是当前对话的成员');
  w.gateway.release();
  await pending;
});

test('补充：/message 的请求不是合法的 JSON 或者没有文字时返回 HTTP 400', async (t) => {
  const w = await world(t);
  const response = await fetch(`${w.hub.url}/message`, { method: 'POST', body: 'not json' });
  assert.equal(response.status, 400);
  assert.equal((await post(`${w.hub.url}/message`, { text: '   ' })).status, 400);
  const health = await fetch(`${w.hub.url}/health`);
  assert.deepEqual(await health.json(), { ok: true, version: w.hub.version });
  await flush();
  void replyJson;
  void startStub;
});

const INITIALIZE = { jsonrpc: '2.0', method: 'initialize', params: { protocolVersion: LATEST_PROTOCOL_VERSION, capabilities: {}, clientInfo: { name: 'hub-core-test', version: '1.0.0' } } };

/** 直接向 /mcp 发请求，初始化一个会话，返回会话编号 */
async function initializeRaw(url: string): Promise<string> {
  const init = await mcpRequest(url, 'POST', { ...INITIALIZE, id: (rawId += 1) });
  assert.equal(init.status, 200, `初始化成功（实际 ${init.status}：${init.body.error?.message ?? ''}）`);
  assert.ok(init.sessionId, '响应中带有会话编号');
  assert.equal(init.body.result?.serverInfo?.name, 'hub-core');
  return init.sessionId!;
}

test('TC-AGT-22（补充用例，OPHE-11）MCP 会话空闲超过 30 分钟之后，用同一个会话编号调用工具仍然成功', async (t) => {
  // OPHE-8 发现的缺陷：中枢服务每分钟检查一次，关闭空闲超过 30 分钟的会话。OpenDesk 只在启动时初始化一次会话，
  // 之后一直用同一个会话编号调用工具；会话被关闭之后，这些调用全部返回 400（Server not initialized）。
  // 这里替换系统的当前时间和定时器来推进时间，不真的等待 30 分钟。
  useFakeTime();
  const { hub } = await startWorld(t);
  const url = `${hub.url}/mcp`;
  // 1. 初始化一个会话，调用一次工具
  const sessionId = await initializeRaw(url);
  const headers = { 'mcp-session-id': sessionId };
  assert.equal((await mcpRequest(url, 'POST', { jsonrpc: '2.0', method: 'notifications/initialized' }, headers)).status, 202);
  assert.equal(hub.agent.mcp.sessionCount(), 1, '初始化之后中枢服务持有一个会话');
  const first = await callRaw(url, sessionId, 'getDeviceState', { deviceIds: ['light.study'] });
  assert.equal(first.status, 200);
  assert.equal(first.outcome.ok, true, '调用一次工具');
  // 2. 空闲 31 分钟：原来关闭会话的时限是 30 分钟，每分钟检查一次
  await advance(31 * 60 * 1000, 60 * 1000);
  // 3. 用同一个会话编号调用 tools/list 和 tools/call
  const list = await mcpRequest(url, 'POST', { jsonrpc: '2.0', id: (rawId += 1), method: 'tools/list' }, headers);
  assert.equal(list.status, 200, `tools/list 成功（实际 ${list.status}：${list.body.error?.message ?? ''}）`);
  assert.equal(list.body.result?.tools?.length, 16);
  const second = await callRaw(url, sessionId, 'getDeviceState', { deviceIds: ['light.study'] });
  assert.equal(second.status, 200, `tools/call 成功（实际 ${second.status}）`);
  assert.notEqual(second.isError, true, '工具没有返回错误');
  assert.deepEqual(second.outcome, first.outcome, '结果与空闲之前相同');
  assert.equal(hub.agent.mcp.sessionCount(), 1, '这个会话仍然被中枢服务持有');
  // 4. 继续空闲 8 小时（例如夜里没有人使用）：调用照常成功
  await advance(8 * 3600 * 1000, 60 * 1000);
  const later = await callRaw(url, sessionId, 'listDevices', {});
  assert.equal(later.status, 200);
  assert.equal(later.outcome.ok, true, '空闲 8 小时之后调用成功');
});

test('TC-AGT-23（补充用例，OPHE-11）不带会话编号的请求：初始化请求照常建立会话；不是初始化的请求照常被拒绝', async (t) => {
  const { hub } = await startWorld(t);
  const url = `${hub.url}/mcp`;
  // 不是初始化的请求：被拒绝，不留下会话
  const list = await mcpRequest(url, 'POST', { jsonrpc: '2.0', id: 1, method: 'tools/list' });
  assert.equal(list.status, 400, '不带会话编号的 tools/list 被拒绝');
  assert.ok(list.body.error, '返回 JSON-RPC 的错误');
  const stream = await mcpRequest(url, 'GET', undefined, { accept: 'text/event-stream' });
  assert.equal(stream.status, 400, '不带会话编号的 GET 被拒绝');
  assert.equal(hub.agent.mcp.sessionCount(), 0, '被拒绝的请求没有留下会话');
  // 初始化请求：照常建立会话
  const sessionId = await initializeRaw(url);
  const headers = { 'mcp-session-id': sessionId };
  assert.equal(hub.agent.mcp.sessionCount(), 1, '初始化请求建立了一个会话');
  assert.equal((await mcpRequest(url, 'POST', { jsonrpc: '2.0', method: 'notifications/initialized' }, headers)).status, 202);
  const tools = await mcpRequest(url, 'POST', { jsonrpc: '2.0', id: (rawId += 1), method: 'tools/list' }, headers);
  assert.equal(tools.status, 200, '带上会话编号之后可以调用');
  assert.equal(tools.body.result?.tools?.length, 16);
});

test('TC-AGT-24（补充用例，OPHE-11）会话一直保留到客户端结束它：客户端结束会话之后，这个会话不再被持有，其他会话不受影响', async (t) => {
  const w = await world(t);
  const hub = w.hub;
  const other = await connect(hub);
  t.after(() => other.close());
  assert.equal(hub.agent.mcp.sessionCount(), 2, '每个客户端各有一个会话');
  assert.equal((await other.call('listDevices')).json.ok, true);
  await other.terminate();
  assert.equal(hub.agent.mcp.sessionCount(), 1, '客户端用 DELETE 结束的会话不再被持有');
  assert.equal((await w.mcp.call('listDevices')).json.ok, true, '另一个会话不受影响');
});
