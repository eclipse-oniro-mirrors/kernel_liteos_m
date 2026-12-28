// 公共基础的单元测试：TC-COM-01 至 TC-COM-15。
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import type { LogRecord } from '../../src/common/types.ts';
import { DEFAULT_CONFIG, loadConfig } from '../../src/common/config.ts';
import { Logger } from '../../src/common/log.ts';
import { GUEST_ID, MemberRegistry, type MemberFile } from '../../src/common/members.ts';
import { identifyMember, type Identity } from '../../src/common/identity.ts';
import { Notifier } from '../../src/common/notify.ts';
import { IdGenerator } from '../../src/common/ids.ts';
import { createHub, parseArgs, type Hub } from '../../src/main.ts';
import { DeviceModule } from '../../src/device/device-module.ts';
import { DslModule } from '../../src/dsl/dsl-module.ts';
import { ProactiveModule } from '../../src/proactive/proactive-module.ts';
import { AgentModule } from '../../src/agent/agent-module.ts';
import { EvolutionModule } from '../../src/evolution/evolution-module.ts';
import { advance, DEFAULTS_DIR, flush, makeTempDir, readJsonl, removeDir, resetTimersAfterEach, sleep, useFakeTime } from '../helpers/harness.ts';
import { replyJson, startHangingStub, startJsonStub, startStub } from '../helpers/http-stub.ts';
import { nodeFetch } from '../helpers/node-fetch.ts';

resetTimersAfterEach();

const MEMBERS: MemberFile = {
  formatVersion: 1,
  members: [
    { memberId: 'owner', name: '所有者', role: 'OWNER', identify: { voiceprint: 'vp-owner' } },
    { memberId: 'admin', name: '管理员', role: 'ADMIN', identify: { appAccount: 'admin@example.com' } },
    { memberId: 'member', name: '成员', role: 'MEMBER', identify: { voiceprint: 'vp-member' } },
    { memberId: 'share', name: '分享用户', role: 'SHARE', identify: {} },
  ],
  vulnerable: false,
};

test('TC-COM-01 config.json 的四种情况', () => {
  const dir = makeTempDir();
  const logger = new Logger(path.join(dir, 'logs'));
  const log = logger.scoped('test');
  // 1. 不存在
  assert.deepEqual(loadConfig(dir, log), DEFAULT_CONFIG);
  // 2. 只写了一部分配置项
  fs.writeFileSync(path.join(dir, 'config.json'), JSON.stringify({ offlineTimeoutMs: 12345, agent: { url: 'http://127.0.0.1:9999/message' } }));
  const partial = loadConfig(dir, log);
  assert.equal(partial.offlineTimeoutMs, 12345);
  assert.equal(partial.agent.url, 'http://127.0.0.1:9999/message');
  assert.equal(partial.agent.timeoutMs, DEFAULT_CONFIG.agent.timeoutMs, '没有写的项取默认值');
  assert.equal(partial.agent.timeoutMs, 270000);
  // 3. 含有没有定义的项
  fs.writeFileSync(path.join(dir, 'config.json'), JSON.stringify({ sceneCooldownMs: 1000, somethingElse: true, vlm: { timeoutMs: 2500, extra: 1 } }));
  const unknown = loadConfig(dir, log);
  assert.equal(unknown.sceneCooldownMs, 1000);
  assert.equal(unknown.vlm.timeoutMs, 2500);
  assert.equal(unknown.offlineTimeoutMs, DEFAULT_CONFIG.offlineTimeoutMs, '无法识别的项取默认值');
  // 4. 含有类型不对的项：使用默认值并写一条警告日志
  fs.writeFileSync(path.join(dir, 'config.json'), JSON.stringify({ offlineTimeoutMs: '很快', identifyConfidence: 2, vlm: { url: 'not a url' }, evolution: { time: '25:61' } }));
  const wrong = loadConfig(dir, log);
  assert.equal(wrong.offlineTimeoutMs, DEFAULT_CONFIG.offlineTimeoutMs);
  assert.equal(wrong.identifyConfidence, DEFAULT_CONFIG.identifyConfidence);
  assert.equal(wrong.vlm.url, '');
  assert.equal(wrong.evolution.time, '03:00');
  const warnings = logger.read(0, Date.now() + 1, ['warn']);
  assert.equal(warnings.length, 4, '类型不对的项各写一条警告日志');
  assert.ok(warnings.every((record) => typeof (record.data as { key: string }).key === 'string'));
  removeDir(dir);
});

test('TC-COM-02 连续写入 499 条日志后再写 1 条：第 500 条时全部写入文件', async () => {
  useFakeTime();
  const dir = makeTempDir();
  const logger = new Logger(path.join(dir, 'logs'));
  for (let i = 0; i < 499; i += 1) logger.append({ kind: 'x', module: 'test', data: { i } });
  await flush();
  assert.equal(fs.existsSync(path.join(dir, 'logs', '2026-06-15.jsonl')), false, '前 499 条只在内存中');
  logger.append({ kind: 'x', module: 'test', data: { i: 499 } });
  await logger.flush();
  assert.equal(readJsonl(path.join(dir, 'logs', '2026-06-15.jsonl')).length, 500, '写入第 500 条时全部写入');
  await logger.close();
  removeDir(dir);
});

test('TC-COM-03 写入 10 条日志，4.9 秒时不写文件，满 5 秒时写入一次', async () => {
  useFakeTime();
  const dir = makeTempDir();
  const logger = new Logger(path.join(dir, 'logs'));
  for (let i = 0; i < 10; i += 1) logger.append({ kind: 'x', module: 'test', data: { i } });
  await advance(4900);
  assert.equal(logger.stats().writes, 0);
  assert.equal(fs.existsSync(path.join(dir, 'logs', '2026-06-15.jsonl')), false);
  await advance(100);
  await logger.flush();
  assert.equal(logger.stats().writes, 1, '满 5 秒时写入文件一次');
  const lines = readJsonl(path.join(dir, 'logs', '2026-06-15.jsonl'));
  assert.equal(lines.length, 10, '文件中每行是一条记录');
  assert.deepEqual(lines.map((line) => (line.data as { i: number }).i), [0, 1, 2, 3, 4, 5, 6, 7, 8, 9]);
  await logger.close();
  removeDir(dir);
});

test('TC-COM-04 按时间范围和类型读取日志', async () => {
  useFakeTime();
  const dir = makeTempDir();
  const logger = new Logger(path.join(dir, 'logs'));
  const start = Date.now();
  const kinds = ['proposal', 'execution', 'gate_receipt', 'proposal'];
  const written: LogRecord[] = [];
  for (let i = 0; i < 8; i += 1) {
    // 时间故意不按写入顺序排列
    const t = start + [700, 100, 500, 300, 800, 200, 600, 400][i];
    written.push({ t, kind: kinds[i % 4], module: 'test', data: { i } });
    logger.append({ t, kind: kinds[i % 4], module: 'test', data: { i } });
  }
  await logger.flush();
  const range = logger.read(start + 200, start + 600);
  assert.deepEqual(range.map((record) => record.t), [start + 200, start + 300, start + 400, start + 500, start + 600], '只返回时间范围内的记录，按时间先后排列');
  const proposals = logger.read(start, start + 1000, ['proposal']);
  assert.deepEqual(proposals.map((record) => (record.data as { i: number }).i), [3, 7, 0, 4], '只返回指定类型的记录，按时间先后排列');
  assert.deepEqual(written.map((record) => record.kind).sort(), kinds.concat(kinds).sort());
  await logger.close();
  removeDir(dir);
});

test('TC-COM-05 把时间推进 181 天后写入一条日志：180 天以前的日志文件被删除', async () => {
  useFakeTime('2026-01-01T10:00:00+08:00');
  const dir = makeTempDir();
  const logs = path.join(dir, 'logs');
  const logger = new Logger(logs);
  logger.append({ kind: 'old', module: 'test', data: {} });
  await logger.flush();
  await advance(3 * 24 * 3600 * 1000, 3600000);
  logger.append({ kind: 'newer', module: 'test', data: {} });
  await logger.flush();
  assert.deepEqual(fs.readdirSync(logs), ['2026-01-01.jsonl', '2026-01-04.jsonl']);
  // 从第一个文件算起推进 181 天
  await advance(178 * 24 * 3600 * 1000, 24 * 3600 * 1000);
  logger.append({ kind: 'today', module: 'test', data: {} });
  await logger.flush();
  const left = fs.readdirSync(logs);
  assert.ok(!left.includes('2026-01-01.jsonl'), '181 天前的日志文件被删除');
  assert.ok(left.includes('2026-01-04.jsonl'), '没有到 180 天的日志文件保留');
  assert.ok(left.includes('2026-07-01.jsonl'));
  await logger.close();
  removeDir(dir);
});

test('TC-COM-06 日志目录无法写入：正在处理的服务不受影响，被丢弃的记录只计数', async () => {
  useFakeTime();
  const dir = makeTempDir();
  const logs = path.join(dir, 'logs');
  const logger = new Logger(logs);
  logger.append({ kind: 'first', module: 'test', data: {} });
  await logger.flush();
  // 把日志目录换成一个同名文件，写入就会失败
  fs.rmSync(logs, { recursive: true, force: true });
  fs.writeFileSync(logs, 'not a directory');
  let served = 0;
  for (let i = 0; i < 3; i += 1) {
    logger.append({ kind: 'x', module: 'test', data: { i } });
    served += 1; // 正在处理的服务照常进行
  }
  await logger.flush();
  assert.equal(served, 3);
  assert.equal(logger.stats().dropped, 3, '被丢弃的记录只计数');
  assert.equal(logger.stats().writeErrors, 1);
  await assert.doesNotReject(logger.close());
  fs.rmSync(logs);
  removeDir(dir);
});

test('TC-COM-07 角色的权重，以及家中是否有需要照护的人', () => {
  const dir = makeTempDir();
  const logger = new Logger(path.join(dir, 'logs'));
  const members = new MemberRegistry({ ...MEMBERS, vulnerable: true });
  assert.equal(members.getRoleWeight('OWNER'), 4);
  assert.equal(members.getRoleWeight('ADMIN'), 3);
  assert.equal(members.getRoleWeight('MEMBER'), 2);
  assert.equal(members.getRoleWeight('SHARE'), 1);
  assert.equal(members.isVulnerable(), true, '与成员文件中的内容一致');
  const file = path.join(dir, 'members.json');
  fs.writeFileSync(file, JSON.stringify({ ...MEMBERS, vulnerable: true }));
  assert.equal(MemberRegistry.load(dir, DEFAULTS_DIR, logger.scoped('test')).isVulnerable(), true);
  removeDir(dir);
});

test('TC-COM-08 members.json 内容不是合法的 JSON，或者成员中没有所有者', () => {
  for (const content of ['{broken', JSON.stringify({ members: [{ memberId: 'a', name: 'A', role: 'ADMIN', identify: {} }], vulnerable: false })]) {
    const dir = makeTempDir();
    const logger = new Logger(path.join(dir, 'logs'));
    const file = path.join(dir, 'members.json');
    fs.writeFileSync(file, content);
    const members = MemberRegistry.load(dir, DEFAULTS_DIR, logger.scoped('test'));
    assert.equal(fs.readFileSync(`${file}.bak`, 'utf8'), content, '原文件改名为以 .bak 结尾的文件');
    const rewritten = JSON.parse(fs.readFileSync(file, 'utf8')) as MemberFile;
    assert.equal(rewritten.members[0].memberId, 'owner', '写入一份默认内容');
    assert.equal(rewritten.members[0].role, 'OWNER');
    assert.equal(members.getMember('owner')?.role, 'OWNER');
    assert.equal(logger.read(0, Date.now() + 1, ['warn']).length, 1, '写一条警告日志');
    removeDir(dir);
  }
});

test('TC-COM-09 身份识别的八种情况', () => {
  const members = new MemberRegistry(MEMBERS);
  const identify = (identity: Identity | undefined): string => identifyMember(identity, members, DEFAULT_CONFIG.identifyConfidence);
  assert.equal(identify({ source: 'voice', voiceprint: 'vp-owner', confidence: 0.8 }), 'owner', '声纹的置信度为 0.8 并且匹配');
  assert.equal(identify({ source: 'voice', voiceprint: 'vp-owner', confidence: 0.79 }), GUEST_ID, '置信度为 0.79');
  assert.equal(identify({ source: 'voice', voiceprint: 'unknown-print', confidence: 0.95 }), GUEST_ID, '声纹没有匹配的成员');
  assert.equal(identify({ source: 'app', appAccount: 'admin@example.com' }), 'admin', 'App 账号匹配');
  assert.equal(identify({ source: 'app', appAccount: 'nobody@example.com' }), GUEST_ID, 'App 账号不匹配');
  assert.equal(identify({ source: 'panel', memberId: 'member' }), 'member', '中控屏提交的成员已登记');
  assert.equal(identify({ source: 'panel', memberId: 'stranger' }), GUEST_ID, '中控屏提交的成员没有登记');
  assert.equal(identify(undefined), GUEST_ID, '没有给出身份信息');
});

test('TC-COM-10 以语音播报和 App 提示两种方式各发送一条通知', async (t) => {
  const tts = await startJsonStub(200, { ok: true });
  const push = await startJsonStub(200, { ok: true });
  t.after(async () => {
    await tts.close();
    await push.close();
  });
  const config = structuredClone(DEFAULT_CONFIG);
  config.voice.url = `${tts.url}/tts`;
  config.push.url = `${push.url}/push`;
  const notifier = new Notifier(config, silentLog(), nodeFetch);
  assert.deepEqual(await notifier.send({ text: '场景已执行', channel: 'tts' }), { ok: true });
  assert.deepEqual(await notifier.send({ text: '有人按门铃', channel: 'app' }), { ok: true });
  assert.equal(tts.requests.length, 1);
  assert.equal(push.requests.length, 1);
  assert.deepEqual(push.requests[0].json, { text: '有人按门铃' }, '请求体中有通知的文字');
});

test('TC-COM-11 发送通知的三种失败情况', async (t) => {
  useFakeTime();
  const config = structuredClone(DEFAULT_CONFIG);
  const logger = new Logger(path.join(makeTempDir(), 'logs'));
  const notifier = new Notifier(config, logger.scoped('notify'), nodeFetch);
  // 1. 地址没有配置
  assert.deepEqual(await notifier.send({ text: 'a', channel: 'tts' }), { ok: false });
  // 2. 对方返回错误
  const failing = await startJsonStub(500, { ok: false });
  config.push.url = `${failing.url}/push`;
  assert.deepEqual(await notifier.send({ text: 'b', channel: 'app' }), { ok: false });
  // 3. 对方 3 秒内没有响应
  const hanging = await startHangingStub();
  config.voice.url = `${hanging.url}/tts`;
  const pending = notifier.send({ text: 'c', channel: 'tts' });
  await advance(3000, 500);
  assert.deepEqual(await pending, { ok: false });
  await flush();
  const failed = logger.read(0, Date.now() + 1, ['notify_failed']);
  assert.equal(failed.length, 3, '各写一条 notify_failed 日志');
  assert.deepEqual(failed.map((record) => (record.data as { reason: string }).reason), ['not_configured', 'http_error', 'timeout']);
  t.after(async () => {
    await failing.close();
    await hanging.close();
    await logger.close();
    removeDir(path.dirname(logger.dir));
  });
});

test('TC-COM-12 告知方式为不告知、只体现在设备状态上时不发送通知', async (t) => {
  const stub = await startJsonStub(200, { ok: true });
  t.after(() => stub.close());
  const config = structuredClone(DEFAULT_CONFIG);
  config.voice.url = `${stub.url}/tts`;
  config.push.url = `${stub.url}/push`;
  const notifier = new Notifier(config, silentLog(), nodeFetch);
  assert.deepEqual(await notifier.sendByLevel('none', 'x'), { ok: true });
  assert.deepEqual(await notifier.sendByLevel('passive', 'x'), { ok: true });
  assert.equal(stub.requests.length, 0, '不发送通知');
});

test('TC-COM-13 用两个不同的前缀各生成 3 个编号', () => {
  const ids = new IdGenerator();
  assert.deepEqual([ids.next('prop'), ids.next('req'), ids.next('prop'), ids.next('req'), ids.next('prop'), ids.next('req')], ['prop-1', 'req-1', 'prop-2', 'req-2', 'prop-3', 'req-3']);
});

test('TC-COM-14 启动参数：给出全部四个参数、只给出数据目录、一个参数也不给', () => {
  const cwd = path.resolve('hub-core');
  const all = parseArgs(['--data-dir', './data-a', '--port', '9000', '--opendesk-config-dir', './cfg', '--agent-workdir', './work'], cwd);
  assert.deepEqual(all, { dataDir: path.resolve(cwd, 'data-a'), port: 9000, configDir: path.resolve(cwd, 'cfg'), workdir: path.resolve(cwd, 'work') });
  const some = parseArgs(['--data-dir', './data-b'], cwd);
  assert.equal(some.dataDir, path.resolve(cwd, 'data-b'));
  assert.equal(some.port, 8767);
  assert.equal(some.configDir, undefined);
  assert.equal(some.workdir, undefined);
  const none = parseArgs([], cwd);
  assert.equal(none.port, 8767, '不给参数时端口是 8767');
  assert.equal(none.dataDir, path.resolve(cwd, 'hub-data'), '数据目录是当前目录下的 hub-data/');
});

test('TC-COM-15 启动和停止：各模块按顺序启动，按相反的顺序停止，退出前日志已经写入文件', async (t) => {
  const gateway = await startStub((_request, res) => replyJson(res, 503, { ok: false, error: 'Agent 尚未就绪' }));
  t.after(() => gateway.close());
  const order: string[] = [];
  // 记录各模块的启动和停止顺序
  const patches: [object, string][] = [
    [DeviceModule.prototype, 'start'],
    [DslModule.prototype, 'start'],
    [ProactiveModule.prototype, 'start'],
    [AgentModule.prototype, 'start'],
    [EvolutionModule.prototype, 'start'],
    [EvolutionModule.prototype, 'stop'],
    [AgentModule.prototype, 'stop'],
    [ProactiveModule.prototype, 'stop'],
    [DslModule.prototype, 'stop'],
    [DeviceModule.prototype, 'stop'],
  ];
  const originals = patches.map(([target, name]) => (target as Record<string, unknown>)[name]);
  patches.forEach(([target, name], index) => {
    (target as Record<string, unknown>)[name] = function (this: unknown, ...args: unknown[]): unknown {
      order.push(name === 'start' ? `start:${index}` : `stop:${index}`);
      return (originals[index] as (this: unknown, ...args: unknown[]) => unknown).apply(this, args);
    };
  });
  t.after(() => patches.forEach(([target, name], index) => ((target as Record<string, unknown>)[name] = originals[index])));
  const dir = makeTempDir();
  const hub: Hub = await createHub({
    dataDir: dir,
    port: 0,
    fetchImpl: nodeFetch,
    configOverrides: { agent: { url: `${gateway.url}/message`, timeoutMs: 3000 } },
  });
  assert.deepEqual(order, ['start:0', 'start:1', 'start:2', 'start:3', 'start:4'], '设备管理、DSL 执行引擎、主动服务引擎、Agent 接入、持续进化的顺序启动（仲裁模块启动时只清空占用表）');
  order.length = 0;
  const startedAt = performance.now();
  await hub.stop();
  const stopMs = performance.now() - startedAt;
  assert.ok(stopMs <= 1000, `停止用时 ${stopMs.toFixed(0)} 毫秒，应在 1 秒内完成`);
  assert.deepEqual(order, ['stop:5', 'stop:6', 'stop:7', 'stop:8', 'stop:9'], '按相反的顺序停止：持续进化、Agent 接入、主动服务引擎、DSL 执行引擎、设备管理');
  const records = readJsonl(path.join(dir, 'logs', `${new Date().getFullYear()}-${String(new Date().getMonth() + 1).padStart(2, '0')}-${String(new Date().getDate()).padStart(2, '0')}.jsonl`));
  assert.ok(records.some((record) => (record.data as { message?: string }).message === '中枢服务已启动'), '退出前日志已经写入文件');
  removeDir(dir);
  await sleep(10);
});

function silentLog() {
  return {
    module: 'test',
    log: () => undefined,
    info: () => undefined,
    warn: () => undefined,
    error: () => undefined,
  };
}
