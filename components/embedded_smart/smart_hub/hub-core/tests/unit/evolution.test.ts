// 持续进化模块的单元测试：TC-EVO-01 至 TC-EVO-10。
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { parse as parseYaml } from 'yaml';
import type { LogRecord } from '../../src/common/types.ts';
import { collectSamples } from '../../src/evolution/collect.ts';
import { createHub, type Hub } from '../../src/main.ts';
import { ROOT, makeTempDir, removeDir, sleep } from '../helpers/harness.ts';
import { startGateway, type GatewayStub } from '../helpers/gateway-stub.ts';
import { nodeFetch } from '../helpers/node-fetch.ts';
import { seedExecution, seedManualOperation } from '../helpers/seed.ts';

interface World {
  hub: Hub;
  gateway: GatewayStub;
}

async function world(t: { after(fn: () => unknown): void }, options: { now?: () => number; steps?: GatewayStub['steps']; readLogs?: (from: number, to: number, kinds?: string[]) => LogRecord[]; agentTimeoutMs?: number } = {}): Promise<World> {
  const dir = makeTempDir();
  const gateway = await startGateway(options.steps);
  const hub = await createHub({
    dataDir: dir,
    port: 0,
    resourceDir: ROOT,
    fetchImpl: nodeFetch,
    now: options.now,
    readLogs: options.readLogs,
    configOverrides: { agent: { url: `${gateway.url}/message`, timeoutMs: options.agentTimeoutMs ?? 6000 } } as never,
  });
  t.after(async () => {
    await hub.stop();
    await gateway.close();
    removeDir(dir);
  });
  return { hub, gateway };
}

const SCENE_ID = 'rule.hallway.lamp';
const RULE = 'key: hallway_lamp_rule\nname: 台灯的规则\nall:\n  - device.door.hallway.open == true\nhold: 2m\n';
const sceneText = (brightness: number): string => `id: ${SCENE_ID}\nname: 玄关台灯\ntrigger:\n  segment: hallway_lamp_rule\nsteps:\n  - target: device.light.hallway\n    set: { brightness: ${brightness} }\n`;

/** 生效一个设置玄关灯亮度的场景，亮度为 50 */
async function lampScene(hub: Hub, rule = RULE): Promise<void> {
  assert.equal(hub.dsl.submitRule(rule).ok, true);
  assert.equal(hub.dsl.submit(sceneText(50), 'agent', true).ok, true);
}

function brightnessOf(hub: Hub, version: number): number {
  const got = hub.dsl.get(SCENE_ID, version);
  assert.equal(got.ok, true);
  return (parseYaml(got.ok ? got.dsl : '') as { steps: { set: { brightness: number } }[] }).steps[0].set.brightness;
}

test('TC-EVO-01 整理反馈：五种日志情况分别得到对应的 outcome', async (t) => {
  const { hub } = await world(t);
  await lampScene(hub);
  seedExecution(hub, { sceneId: SCENE_ID, feedback: 'implicit_negative', override: { deviceId: 'light.hallway', point: 'brightness', value: 90 } });
  seedExecution(hub, { sceneId: SCENE_ID, feedback: 'explicit_negative', memberId: 'owner' });
  seedExecution(hub, { sceneId: SCENE_ID, feedback: 'explicit_positive' });
  seedExecution(hub, { sceneId: SCENE_ID, feedback: 'accepted' });
  seedExecution(hub, { sceneId: SCENE_ID, feedback: 'none' });
  // 没有执行成功的提议不作为样本
  hub.logger.append({ t: Date.now(), kind: 'proposal', module: 'proactive', data: { proposalId: 'prop-not-run', sceneId: SCENE_ID, version: 1, requestId: 'req-not-run' } });
  const samples = collectSamples(hub.logger.read(0, Date.now() + 1));
  assert.deepEqual(samples.map((sample) => sample.outcome), ['implicit_negative', 'explicit_negative', 'explicit_positive', 'accepted', 'unknown']);
  assert.deepEqual(samples[0].overrides, [{ deviceId: 'light.hallway', point: 'brightness', value: 90 }], 'overrides 取记录中改动后的值');
  assert.equal(samples[1].memberId, 'owner', 'memberId 取显式反馈记录中的成员标识');
});

test('TC-EVO-02 同一个设备功能点被手动改动 5 次，中位数与设置值相差超过容差：生成新版本，设置值是中位数', async (t) => {
  const { hub } = await world(t);
  await lampScene(hub);
  for (const value of [90, 92, 88, 91, 89]) seedExecution(hub, { sceneId: SCENE_ID, feedback: 'implicit_negative', override: { deviceId: 'light.hallway', point: 'brightness', value } });
  const result = await hub.evolution.run();
  assert.equal(result.setAdjustments, 1);
  assert.deepEqual(hub.dsl.getEntry(SCENE_ID)?.versions, [1, 2], '生成一个新的版本');
  assert.equal(brightnessOf(hub, 2), 90, '设置值是中位数');
  assert.equal(hub.dsl.getEntry(SCENE_ID)?.current, 2, '新版本直接生效');
  const adjustment = hub.evolution.profile.adjustments.at(-1);
  assert.ok(adjustment);
  assert.equal(adjustment.kind, 'set');
  assert.equal(adjustment.target, 'light.hallway.brightness');
  assert.deepEqual([adjustment.from, adjustment.to, adjustment.sampleCount, adjustment.version], [50, 90, 5, 2], '画像中记录了这次调整');
  assert.equal(hub.logger.read(0, Date.now() + 1, ['param_adjusted']).length, 1);
});

test('TC-EVO-03 改动 4 次，或者改动 5 次但中位数与设置值相差不超过容差：不生成新的版本', async (t) => {
  const { hub } = await world(t);
  await lampScene(hub);
  for (const value of [90, 80, 70, 95]) seedExecution(hub, { sceneId: SCENE_ID, feedback: 'implicit_negative', override: { deviceId: 'light.hallway', point: 'brightness', value } });
  assert.equal((await hub.evolution.run()).setAdjustments, 0, '改动少于 5 次时不调整');
  for (const value of [52, 53, 51, 49, 50]) seedExecution(hub, { sceneId: SCENE_ID, feedback: 'implicit_negative', override: { deviceId: 'light.hallway', point: 'brightness', value } });
  assert.equal((await hub.evolution.run()).setAdjustments, 0, '中位数与设置值相差不超过容差（取值范围的 10%）时不调整');
  assert.deepEqual(hub.dsl.getEntry(SCENE_ID)?.versions, [1]);
});

test('TC-EVO-04 一个场景执行了 10 次，其中 4 次是负反馈：规则信号的保持时间增加 60 秒', async (t) => {
  const { hub } = await world(t);
  await lampScene(hub);
  for (let i = 0; i < 6; i += 1) seedExecution(hub, { sceneId: SCENE_ID, feedback: 'accepted' });
  for (let i = 0; i < 4; i += 1) seedExecution(hub, { sceneId: SCENE_ID, feedback: 'explicit_negative' });
  const result = await hub.evolution.run();
  assert.equal(result.holdAdjustments, 1);
  assert.equal(hub.dsl.getRule('hallway_lamp_rule')?.holdMs, 3 * 60 * 1000, '保持时间从 2 分钟增加到 3 分钟');
  assert.deepEqual(hub.proactive.engine.get('hallway_lamp_rule')?.def.holdMs, 3 * 60 * 1000, '主动服务引擎拿到了新的定义');
  // 执行次数不足 10 次时不调整
  const other = 'key: other_rule\nname: 另一个规则\nall:\n  - device.door.hallway.open == true\n';
  hub.dsl.submitRule(other);
  hub.dsl.submit(`id: rule.hallway.other\nname: 另一个场景\ntrigger:\n  segment: other_rule\nsteps:\n  - target: device.light.hallway\n    set: { switch: true }\n`, 'agent', true);
  for (let i = 0; i < 5; i += 1) seedExecution(hub, { sceneId: 'rule.hallway.other', feedback: 'explicit_negative' });
  await hub.evolution.run();
  assert.equal(hub.dsl.getRule('other_rule')?.holdMs, 0, '执行 5 次（负反馈比例很高）但不到 10 次，不调整保持时间');
});

test('TC-EVO-05 调整之后，新版本执行 10 次，负反馈的比例比调整前高出 10 个百分点以上：场景回到上一个版本', async (t) => {
  const { hub } = await world(t);
  await lampScene(hub);
  for (let i = 0; i < 10; i += 1) seedExecution(hub, { sceneId: SCENE_ID, feedback: 'accepted' });
  for (const value of [90, 92, 88, 91, 89]) seedExecution(hub, { sceneId: SCENE_ID, feedback: 'implicit_negative', override: { deviceId: 'light.hallway', point: 'brightness', value } });
  await hub.evolution.run();
  assert.equal(hub.dsl.getEntry(SCENE_ID)?.current, 2);
  const adjustment = hub.evolution.profile.adjustments.at(-1)!;
  assert.equal(adjustment.baselineNegativeRate, 5 / 15, '记下调整前的负反馈比例');
  // 调整是两天前做的
  const adjustedAt = Date.now() - 2 * 24 * 3600 * 1000;
  adjustment.at = adjustedAt;
  for (let i = 0; i < 2; i += 1) seedExecution(hub, { sceneId: SCENE_ID, version: 2, feedback: 'accepted', ts: adjustedAt + 1000 });
  for (let i = 0; i < 8; i += 1) seedExecution(hub, { sceneId: SCENE_ID, version: 2, feedback: 'explicit_negative', ts: adjustedAt + 2000 });
  const result = await hub.evolution.run();
  assert.deepEqual(result.rolledBack, [SCENE_ID]);
  assert.equal(hub.dsl.getEntry(SCENE_ID)?.current, 3, '回滚生成一个新版本');
  assert.equal(brightnessOf(hub, 3), 50, '内容与上一个版本相同');
  assert.equal(hub.evolution.profile.adjustments.filter((item) => item.kind === 'set').length, 0, '画像中的这条调整记录被删除');
  assert.equal(hub.logger.read(0, Date.now() + 1, ['scene_rolled_back']).length, 1);
});

test('TC-EVO-06 习惯模式：出现 5 次且没有被场景覆盖的请求起草；已被覆盖的不请求；每天最多请求 3 个', async (t) => {
  const { hub, gateway } = await world(t);
  await lampScene(hub);
  // 已生效的场景把油烟机设为 2 档：覆盖“把 speed 设为 2”的习惯
  hub.dsl.submit('id: rule.kitchen.hood\nname: 油烟机二档\ntrigger:\n  intents: ["炒菜"]\nsteps:\n  - target: device.hood.kitchen\n    set: { speed: 2 }\n', 'agent', true);
  for (let i = 0; i < 5; i += 1) seedManualOperation(hub, { deviceId: 'hood.kitchen', point: 'speed', value: 2, hour: 9 });
  for (let i = 0; i < 4; i += 1) seedManualOperation(hub, { deviceId: 'ac.living', point: 'temperature', value: 26, hour: 9 });
  for (let i = 0; i < 7; i += 1) seedManualOperation(hub, { deviceId: 'light.study', point: 'brightness', value: 70, hour: 9 });
  for (let i = 0; i < 6; i += 1) seedManualOperation(hub, { deviceId: 'light.kitchen_1', point: 'switch', value: true, hour: 9 });
  for (let i = 0; i < 5; i += 1) seedManualOperation(hub, { deviceId: 'light.kitchen_2', point: 'switch', value: true, hour: 9 });
  for (let i = 0; i < 5; i += 1) seedManualOperation(hub, { deviceId: 'light.living', point: 'switch', value: true, hour: 10 });
  const result = await hub.evolution.run();
  assert.equal(result.habits, 5, '出现 5 次及以上的分组共 5 组，出现 4 次的那组被忽略');
  assert.equal(result.requested, 3, '每天最多请求起草 3 个');
  const requested = hub.evolution.profile.habits.filter((habit) => habit.requestedAt !== undefined).map((habit) => habit.deviceId);
  assert.ok(requested.includes('light.study') && requested.includes('light.kitchen_1'), '按出现次数从多到少选取');
  assert.ok(!requested.includes('hood.kitchen'), '已被场景覆盖的不请求');
  assert.equal((hub.evolution.profile.habits.find((habit) => habit.deviceId === 'hood.kitchen') as { covered?: boolean } | undefined)?.covered, true, '已覆盖的记入画像');
  assert.equal(gateway.messages.length, 3);
  assert.match(gateway.messages[0], /请为它起草一个场景，保存为草稿/);
  assert.match(gateway.messages[0], /最近 14 天出现 7 次/);
  assert.equal(hub.logger.read(0, Date.now() + 1, ['habit_found']).filter((record) => (record.data as { requested: boolean }).requested).length, 3);
});

test('TC-EVO-07 到了配置的时刻运行一次；上一次运行还没有结束时再次到达运行时刻，跳过这一次', async (t) => {
  const clock = { now: new Date(2026, 5, 15, 2, 58, 0).getTime() };
  const { hub, gateway } = await world(t, { now: () => clock.now, steps: [{ hang: true }] });
  for (let i = 0; i < 5; i += 1) seedManualOperation(hub, { deviceId: 'light.study', point: 'brightness', value: 70, ts: clock.now - 3 * 3600 * 1000 + i });
  hub.config.evolution.time = '03:00';
  hub.evolution.checkDue();
  assert.equal(hub.evolution.lastRunAt(), undefined, '还没有到运行的时刻');
  clock.now += 2 * 60000;
  hub.evolution.checkDue();
  assert.equal(hub.evolution.lastRunAt(), clock.now, '到了配置的时刻运行一次');
  await sleep(300);
  assert.deepEqual(gateway.messages.length, 1, '运行中正在请求 Agent（这一请求还没有返回）');
  hub.evolution.checkDue();
  assert.equal(hub.evolution.lastRunAt(), clock.now - 2 * 60000 + 2 * 60000, '同一天只运行一次');
  clock.now += 24 * 3600 * 1000;
  hub.evolution.checkDue();
  assert.equal(hub.evolution.lastRunAt(), clock.now - 24 * 3600 * 1000, '上一次运行还没有结束时，跳过这一次');
  assert.ok(hub.logger.read(0, Date.now() + 1, ['info']).some((record) => String((record.data as { message: string }).message).includes('跳过这一次')));
  gateway.release();
  await sleep(300);
  // 上一次运行结束后，再次到达运行时刻可以运行
  clock.now += 24 * 3600 * 1000;
  hub.evolution.checkDue();
  await sleep(300);
  assert.equal(hub.evolution.lastRunAt(), clock.now);
});

test('TC-EVO-08 日志读取失败、提交的场景没有通过静态检查、请求 Agent 失败、画像文件损坏', async (t) => {
  {
    // 日志读取失败：本次运行结束
    const { hub } = await world(t, { readLogs: () => { throw new Error('读不出来'); } });
    await lampScene(hub);
    const result = await hub.evolution.run();
    assert.equal(result.ran, true);
    assert.equal(result.setAdjustments + result.holdAdjustments + result.requested, 0, '本次运行结束，没有做任何调整');
    assert.ok(hub.logger.read(0, Date.now() + 1, ['error']).some((record) => String((record.data as { message: string }).message).includes('读取日志失败')));
  }
  {
    // 调整后的场景没有通过静态检查（设备已经被注销）：不入库
    const { hub } = await world(t);
    await lampScene(hub);
    for (const value of [90, 92, 88, 91, 89]) seedExecution(hub, { sceneId: SCENE_ID, feedback: 'implicit_negative', override: { deviceId: 'light.hallway', point: 'brightness', value } });
    hub.device.unregisterDevice('light.hallway');
    assert.equal((await hub.evolution.run()).setAdjustments, 0);
    assert.deepEqual(hub.dsl.getEntry(SCENE_ID)?.versions, [1], '不入库');
    assert.equal(hub.evolution.profile.adjustments.length, 0);
  }
  {
    // 请求 Agent 失败：这个习惯模式不标记为已请求，下一次运行重新处理
    const { hub } = await world(t, { steps: Array.from({ length: 5 }, () => ({ status: 503, body: { ok: false, error: 'Agent 尚未就绪' } })), agentTimeoutMs: 1500 });
    for (let i = 0; i < 5; i += 1) seedManualOperation(hub, { deviceId: 'light.study', point: 'brightness', value: 70, hour: 9 });
    const first = await hub.evolution.run();
    assert.equal(first.requested, 0);
    assert.equal(hub.evolution.profile.habits[0]?.requestedAt, undefined, '不标记为已请求');
    assert.equal(hub.logger.read(0, Date.now() + 1, ['habit_found']).some((record) => (record.data as { requested: boolean }).requested === false), true);
  }
  {
    // profiles.json 的内容损坏：原文件被备份
    const dir = makeTempDir();
    fs.mkdirSync(path.join(dir, 'evolution'), { recursive: true });
    fs.writeFileSync(path.join(dir, 'evolution', 'profiles.json'), '{broken');
    const gateway = await startGateway();
    const hub = await createHub({ dataDir: dir, port: 0, resourceDir: ROOT, fetchImpl: nodeFetch, configOverrides: { agent: { url: `${gateway.url}/message`, timeoutMs: 2000 } } as never });
    try {
      assert.equal(fs.existsSync(path.join(dir, 'evolution', 'profiles.json.bak')), true, '原文件被备份');
      assert.deepEqual(hub.evolution.profile.adjustments, []);
    } finally {
      await hub.stop();
      await gateway.close();
      removeDir(dir);
    }
  }
});

test('TC-EVO-09 保持时间已经达到 600 秒时仍然需要延长；调整之后还不到一天', async (t) => {
  {
    const { hub } = await world(t);
    await lampScene(hub, RULE.replace('hold: 2m', 'hold: 10m'));
    for (let i = 0; i < 10; i += 1) seedExecution(hub, { sceneId: SCENE_ID, feedback: 'explicit_negative' });
    assert.equal((await hub.evolution.run()).holdAdjustments, 0);
    assert.equal(hub.dsl.getRule('hallway_lamp_rule')?.holdMs, 600000, '保持时间保持 600 秒');
  }
  {
    const { hub } = await world(t);
    await lampScene(hub);
    for (let i = 0; i < 10; i += 1) seedExecution(hub, { sceneId: SCENE_ID, feedback: 'accepted' });
    for (const value of [90, 92, 88, 91, 89]) seedExecution(hub, { sceneId: SCENE_ID, feedback: 'implicit_negative', override: { deviceId: 'light.hallway', point: 'brightness', value } });
    await hub.evolution.run();
    for (let i = 0; i < 10; i += 1) seedExecution(hub, { sceneId: SCENE_ID, version: 2, feedback: 'explicit_negative' });
    const result = await hub.evolution.run();
    assert.deepEqual(result.rolledBack, [], '调整之后还不到一天，不检查效果');
    assert.equal(hub.evolution.profile.adjustments.filter((item) => item.kind === 'set').length, 1, '这次调整的记录仍然保留');
    assert.equal(hub.dsl.getEntry(SCENE_ID)?.current, 2);
  }
});

test('TC-EVO-10 性能：处理 14 天、5 万条日志的一次完整运行不超过 10 秒', async (t) => {
  const { hub } = await world(t);
  await lampScene(hub);
  const logs = path.join(hub.dataDir, 'logs');
  const now = Date.now();
  const kinds = ['proposal', 'execution', 'feedback_accepted_default', 'situation_write', 'manual_operation'];
  const perDay = Math.ceil(50000 / 14);
  let counter = 0;
  for (let day = 13; day >= 0; day -= 1) {
    const date = new Date(now - day * 24 * 3600 * 1000);
    const lines: string[] = [];
    for (let i = 0; i < perDay && counter < 50000; i += 1, counter += 1) {
      const kind = kinds[i % kinds.length];
      const data = kind === 'proposal' ? { proposalId: `p-${counter}`, sceneId: SCENE_ID, version: 1, requestId: `r-${counter}` } : kind === 'execution' ? { requestId: `r-${counter - 1}`, status: 'succeeded' } : { key: 'room.study.presence', value: '有人' };
      lines.push(JSON.stringify({ t: now - day * 24 * 3600 * 1000 + i, kind, module: 'test', data }));
    }
    fs.writeFileSync(path.join(logs, `${date.getFullYear()}-${String(date.getMonth() + 1).padStart(2, '0')}-${String(date.getDate()).padStart(2, '0')}.jsonl`), lines.join('\n') + '\n');
  }
  await hub.logger.flush();
  const started = performance.now();
  const result = await hub.evolution.run();
  const elapsed = performance.now() - started;
  assert.equal(result.ran, true);
  assert.ok(elapsed <= 10000, `一次完整的运行用了 ${elapsed.toFixed(0)} 毫秒`);
  assert.ok(result.samples > 5000, `整理了 ${result.samples} 次场景执行`);
});
