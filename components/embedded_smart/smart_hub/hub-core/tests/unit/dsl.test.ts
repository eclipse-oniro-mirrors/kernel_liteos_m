// DSL 执行引擎（含场景库）的单元测试：TC-DSL-01 至 TC-DSL-18。
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { parse as parseYaml } from 'yaml';
import type { ExecutionReceipt, TriggerRegistration } from '../../src/common/types.ts';
import { DEFAULT_CONFIG } from '../../src/common/config.ts';
import { Logger } from '../../src/common/log.ts';
import { Notifier } from '../../src/common/notify.ts';
import type { GateRequest } from '../../src/gate/types.ts';
import { DslModule } from '../../src/dsl/dsl-module.ts';
import { valuesConsistent } from '../../src/dsl/executor.ts';
import { compileScene } from '../../src/dsl/compiler.ts';
import { advance, flush, makeTempDir, removeDir, resetTimersAfterEach, useFakeTime } from '../helpers/harness.ts';

resetTimersAfterEach();
import { FakeDevice, lamp } from '../helpers/fake-device.ts';
import { replyJson, startStub } from '../helpers/http-stub.ts';
import { nodeFetch } from '../helpers/node-fetch.ts';

const SCENE_ID = 'rule.living.lamp_on';

function sceneYaml(steps: string, extra = ''): string {
  return `id: ${SCENE_ID}\nname: 客厅灯\n${extra}steps:\n${steps}\n`;
}

function standardDevice(): FakeDevice {
  return new FakeDevice()
    .add(lamp('lamp1'))
    .add(lamp('lamp2'))
    .addGroup('group.living_lamps', ['lamp1', 'lamp2'])
    .add({
      deviceId: 'door.living',
      room: 'living',
      properties: [{ name: 'open', type: 'boolean' }, { name: 'locked', type: 'boolean' }],
      functionPoints: [{ name: 'locked', type: 'boolean', reversible: false, intrusion: 'physical', privacy: false }],
    })
    .add({
      deviceId: 'radar.living',
      room: 'living',
      properties: [{ name: 'presence', type: 'boolean', signal: 'presence' }],
    })
    .add({
      deviceId: 'camera.study',
      room: 'study',
      properties: [{ name: 'switch', type: 'boolean' }],
      functionPoints: [{ name: 'switch', type: 'boolean', reversible: true, intrusion: 'none', privacy: true }],
    });
}

interface Harness {
  dir: string;
  fake: FakeDevice;
  config: typeof DEFAULT_CONFIG;
  logger: Logger;
  dsl: DslModule;
  triggers: { registered: TriggerRegistration[]; unregistered: string[] };
  gateRequests: GateRequest[];
  receipts: ExecutionReceipt[];
  notifier: Notifier;
}

function setup(t: { after(fn: () => unknown): void }, options: { start?: boolean; fake?: FakeDevice } = {}): Harness {
  useFakeTime();
  const dir = makeTempDir();
  const fake = options.fake ?? standardDevice();
  const config = structuredClone(DEFAULT_CONFIG);
  const logger = new Logger(path.join(dir, 'logs'));
  const notifier = new Notifier(config, logger.scoped('test'));
  const dsl = new DslModule({ dataDir: dir, config, logger, device: fake, notifier, fetchImpl: nodeFetch });
  const triggers = { registered: [] as TriggerRegistration[], unregistered: [] as string[] };
  const gateRequests: GateRequest[] = [];
  dsl.setProactive({
    setRules: () => undefined,
    registerTrigger: (registration) => {
      triggers.registered.push(registration);
    },
    unregisterTrigger: (sceneId) => {
      triggers.unregistered.push(sceneId);
    },
  });
  dsl.setGate({
    request: async (request) => {
      gateRequests.push(request);
      return { requestId: request.requestId, decision: 'admit' };
    },
  });
  const receipts: ExecutionReceipt[] = [];
  dsl.onReceipt((receipt) => receipts.push(receipt));
  if (options.start !== false) dsl.start();
  t.after(async () => {
    await dsl.stop();
    await logger.close();
    removeDir(dir);
  });
  return { dir, fake, config, logger, dsl, triggers, gateRequests, receipts, notifier };
}

/** 推进时间，直到收到第 count 条执行回执 */
async function waitFor(h: Harness, count: number, maxMs = 600000): Promise<ExecutionReceipt> {
  let waited = 0;
  while (h.receipts.length < count && waited < maxMs) {
    await advance(250);
    waited += 250;
  }
  assert.ok(h.receipts.length >= count, `应收到第 ${count} 条执行回执，实际 ${h.receipts.length} 条`);
  return h.receipts[count - 1];
}

test('TC-DSL-01 格式检查与引用校验：每一种错误码都不入库', async (t) => {
  const h = setup(t);
  const good = '  - target: device.lamp1\n    set: { switch: true }\n';
  const cases: { name: string; text: string; code: string }[] = [
    { name: '无法解析', text: 'id: [unclosed\nname: x', code: 'bad_yaml' },
    { name: '标识格式不对', text: 'id: living.lamp\nname: x\ntrigger:\n  intents: ["开灯"]\nsteps:\n' + good, code: 'bad_id' },
    { name: '缺少名称', text: `id: ${SCENE_ID}\ntrigger:\n  intents: ["开灯"]\nsteps:\n` + good, code: 'bad_name' },
    { name: '没有触发方式', text: `id: ${SCENE_ID}\nname: x\nsteps:\n` + good, code: 'bad_trigger' },
    { name: '步骤格式不对', text: `id: ${SCENE_ID}\nname: x\ntrigger:\n  intents: ["开灯"]\nsteps:\n  - foo: bar\n`, code: 'bad_step' },
    { name: '设备不存在', text: sceneYaml('  - target: device.nope\n    set: { switch: true }\n', 'trigger:\n  intents: ["开灯"]\n'), code: 'unknown_device' },
    { name: '设备组不存在', text: sceneYaml('  - target: group.nope\n    set: { switch: true }\n', 'trigger:\n  intents: ["开灯"]\n'), code: 'unknown_group' },
    { name: '功能点不存在', text: sceneYaml('  - target: device.lamp1\n    set: { color: 1 }\n', 'trigger:\n  intents: ["开灯"]\n'), code: 'unknown_point' },
    { name: '值超出范围', text: sceneYaml('  - target: device.lamp1\n    set: { brightness: 500 }\n', 'trigger:\n  intents: ["开灯"]\n'), code: 'bad_value' },
    { name: '信号不存在', text: sceneYaml(good, 'trigger:\n  intents: ["开灯"]\ngate:\n  - nope.signal\n'), code: 'unknown_signal' },
  ];
  for (const item of cases) {
    const result = h.dsl.submit(item.text, 'agent', true);
    assert.equal(result.ok, false, item.name);
    assert.equal(result.ok ? '' : result.code, 'static_check_failed', item.name);
    const errors = result.ok ? [] : result.errors ?? [];
    assert.ok(errors.some((error) => error.code === item.code), `${item.name}：应返回 ${item.code}，实际 ${JSON.stringify(errors)}`);
    for (const error of errors) assert.ok(error.field !== undefined && typeof error.message === 'string', `${item.name}：错误应带有出错的字段`);
  }
  assert.deepEqual(h.dsl.list(), [], '都不入库');
  assert.equal(fs.existsSync(path.join(h.dir, 'dsl', 'scenes', 'living.lamp')), false);
});

test('TC-DSL-02 蕴含剔除：与规则信号定义条件相同的前置条件被剔除', async (t) => {
  const h = setup(t);
  const rule = h.dsl.submitRule('key: hall_occupied\nname: 门开着\nall:\n  - device.door.living.open == true\n');
  assert.equal(rule.ok, true);
  const result = h.dsl.submit(
    sceneYaml('  - target: device.lamp1\n    set: { switch: true }\n', 'trigger:\n  segment: hall_occupied\ngate:\n  - device.door.living.open == true\n  - room.living.presence == 有人\n'),
    'agent',
    true,
  );
  assert.equal(result.ok, true);
  assert.ok(result.ok && result.warnings.some((warning) => warning.code === 'implied_gate'), JSON.stringify(result));
  const stored = parseYaml(h.dsl.get(SCENE_ID).ok ? (h.dsl.get(SCENE_ID) as { dsl: string }).dsl : '') as { gate: string[] };
  assert.deepEqual(stored.gate, ['room.living.presence == 有人']);
});

test('TC-DSL-03 冲突集按设备组展开后的设备计算', async (t) => {
  const h = setup(t);
  const first = h.dsl.submit(sceneYaml('  - target: group.living_lamps\n    set: { brightness: 80 }\n', 'trigger:\n  intents: ["亮一点"]\n'), 'agent', true);
  assert.equal(first.ok, true);
  const entry = h.dsl.getEntry(SCENE_ID);
  assert.deepEqual(entry?.conflictSet, ['lamp1.brightness', 'lamp2.brightness']);
  const second = h.dsl.submit('id: rule.living.lamp_up\nname: 台灯调亮\ntrigger:\n  intents: ["调亮"]\nsteps:\n  - target: device.lamp2\n    set: { brightness: 90 }\n', 'agent', true);
  assert.equal(second.ok, true);
  assert.ok(second.ok && second.warnings.some((warning) => warning.code === 'conflict_overlap'), JSON.stringify(second));
});

test('TC-DSL-04 确认后执行：设置了不可逆的功能点时标记为确认后执行', async (t) => {
  const h = setup(t);
  const result = h.dsl.submit(sceneYaml('  - target: device.door.living\n    set: { locked: false }\n', 'trigger:\n  intents: ["开门"]\n'), 'agent', false);
  assert.equal(result.ok, true);
  assert.equal(h.dsl.getEntry(SCENE_ID)?.confirmRequired, true);
});

test('TC-DSL-05 版本管理：版本号依次是 1、2、3，文本中的版本号被忽略', async (t) => {
  const h = setup(t);
  for (const written of [9, 1, 100]) {
    const result = h.dsl.submit(sceneYaml('  - target: device.lamp1\n    set: { switch: true }\n', `version: ${written}\ntrigger:\n  intents: ["开灯"]\n`), 'agent', true);
    assert.equal(result.ok, true);
  }
  const entry = h.dsl.getEntry(SCENE_ID);
  assert.deepEqual(entry?.versions, [1, 2, 3]);
  assert.equal(entry?.current, 3);
  const current = h.dsl.get(SCENE_ID);
  assert.equal(current.ok, true);
  assert.equal(current.ok ? current.version : 0, 3, '不带版本号读取时得到当前生效的版本');
  assert.match(current.ok ? current.dsl : '', /version: 3\n/);
  const first = h.dsl.get(SCENE_ID, 1);
  assert.equal(first.ok ? first.version : 0, 1);
});

test('TC-DSL-06 生效与下线：草稿不能执行，也没有登记触发方式', async (t) => {
  const h = setup(t);
  const rule = h.dsl.submitRule('key: someone_home\nname: 有人在家\nall:\n  - room.living.presence == 有人\n');
  assert.equal(rule.ok, true);
  const draft = h.dsl.submit(sceneYaml('  - target: device.lamp1\n    set: { switch: true }\n', 'trigger:\n  segment: someone_home\n'), 'agent', false);
  assert.equal(draft.ok, true);
  assert.equal(h.triggers.registered.length, 0, '草稿不登记触发方式');
  h.dsl.execute({ kind: 'scene', directiveId: 'dir-1', sceneId: SCENE_ID, version: 0, requestId: 'req-1', source: 'agent' });
  const failed = await waitFor(h, 1);
  assert.equal(failed.status, 'failed');
  assert.equal(failed.reason, 'scene_inactive');
  assert.deepEqual(h.fake.calls, []);
  assert.equal(h.dsl.activate(SCENE_ID).ok, true);
  assert.equal(h.triggers.registered.length, 1);
  assert.equal(h.triggers.registered[0].segment, 'someone_home');
  assert.equal(h.triggers.registered[0].version, draft.ok ? draft.version : 0);
  h.dsl.execute({ kind: 'scene', directiveId: 'dir-2', sceneId: SCENE_ID, version: 0, requestId: 'req-2', source: 'agent' });
  h.fake.setState('lamp1', { switch: true });
  await waitFor(h, 2);
  assert.equal(h.receipts[1].status, 'succeeded');
  assert.equal(h.dsl.retire(SCENE_ID).ok, true);
  assert.deepEqual(h.triggers.unregistered, [SCENE_ID]);
});

test('TC-DSL-07 回滚：生成一个内容与上一个版本相同的新版本；只有一个版本时返回 no_previous', async (t) => {
  const h = setup(t);
  const text = (brightness: number): string => sceneYaml(`  - target: device.lamp1\n    set: { brightness: ${brightness} }\n`, 'trigger:\n  intents: ["调亮"]\n');
  h.dsl.submit(text(10), 'agent', true);
  h.dsl.submit(text(20), 'agent', true);
  const rolled = h.dsl.rollback(SCENE_ID);
  assert.equal(rolled.ok, true);
  assert.equal(rolled.ok ? rolled.version : 0, 3);
  assert.equal(rolled.ok ? rolled.from : 0, 1);
  const strip = (value: unknown): unknown => {
    const doc = { ...(value as Record<string, unknown>) };
    delete doc.version;
    return doc;
  };
  const v1 = parseYaml((h.dsl.get(SCENE_ID, 1) as { dsl: string }).dsl);
  const v3 = parseYaml((h.dsl.get(SCENE_ID, 3) as { dsl: string }).dsl);
  assert.deepEqual(strip(v3), strip(v1));
  assert.equal(h.dsl.getEntry(SCENE_ID)?.current, 3);
  h.dsl.submit('id: rule.living.single\nname: 只有一个版本\ntrigger:\n  intents: ["开灯"]\nsteps:\n  - target: device.lamp1\n    set: { switch: true }\n', 'agent', true);
  const single = h.dsl.rollback('rule.living.single');
  assert.equal(single.ok, false);
  assert.equal(single.ok ? '' : single.code, 'no_previous');
});

test('TC-DSL-08 前置检查：有一个谓词不满足时一个步骤都不执行', async (t) => {
  const h = setup(t);
  h.dsl.submit(sceneYaml('  - target: device.lamp1\n    set: { switch: true }\n', 'trigger:\n  intents: ["开灯"]\ngate:\n  - device.lamp2.switch == true\n'), 'agent', true);
  h.dsl.execute({ kind: 'scene', directiveId: 'dir-1', sceneId: SCENE_ID, version: 0, requestId: 'req-1', source: 'agent' });
  const receipt = await waitFor(h, 1);
  assert.equal(receipt.status, 'failed');
  assert.equal(receipt.reason, 'gate_failed');
  assert.deepEqual(h.fake.calls, []);
});

test('TC-DSL-09 回读与补发：第一次不一致的设备被补发一次', async (t) => {
  const h = setup(t);
  // lamp1 第一次回读时不一致，补发后才生效；lamp2 两次都不一致
  const seen: Record<string, number> = { lamp1: 0, lamp2: 0 };
  h.fake.onControl = (deviceId, set) => {
    seen[deviceId] += 1;
    if (deviceId === 'lamp1' && seen.lamp1 === 2) h.fake.setState('lamp1', set);
    return undefined;
  };
  h.dsl.submit(sceneYaml('  - parallel:\n      - target: device.lamp1\n        set: { switch: true }\n      - target: device.lamp2\n        set: { switch: true }\n', 'trigger:\n  intents: ["开灯"]\n'), 'agent', true);
  h.dsl.execute({ kind: 'scene', directiveId: 'dir-1', sceneId: SCENE_ID, version: 0, requestId: 'req-1', source: 'agent' });
  const receipt = await waitFor(h, 1);
  assert.equal(seen.lamp1, 2, 'lamp1 被补发一次');
  assert.equal(seen.lamp2, 2, 'lamp2 也被补发一次');
  assert.deepEqual(receipt.failures, [{ deviceId: 'lamp2', point: 'switch', code: 'not_effective' }], 'lamp1 不计入失败');
  assert.equal(receipt.status, 'partial');
  assert.equal(receipt.reason, 'device_failed');
});

test('TC-DSL-10 when 与 on_fail：条件不满足的步骤被跳过；abort 后不再执行后面的步骤', async (t) => {
  const h = setup(t);
  h.dsl.submit(
    sceneYaml(
      '  - target: device.lamp1\n    set: { switch: true }\n    when: device.lamp2.switch == true\n' +
        '  - target: device.lamp2\n    set: { switch: true }\n    on_fail: abort\n' +
        '  - target: device.lamp1\n    set: { brightness: 50 }\n',
      'trigger:\n  intents: ["开灯"]\n',
    ),
    'agent',
    true,
  );
  h.dsl.execute({ kind: 'scene', directiveId: 'dir-1', sceneId: SCENE_ID, version: 0, requestId: 'req-1', source: 'agent' });
  const receipt = await waitFor(h, 1);
  assert.equal(receipt.status, 'failed');
  assert.equal(receipt.reason, 'aborted');
  assert.deepEqual(h.fake.calls.map((call) => call.deviceId), ['lamp2', 'lamp2'], '第一步被跳过，最后一步没有执行');
});

test('TC-DSL-11 再次触发：旧实例的回执原因为 cancelled，新实例执行完成', async (t) => {
  const h = setup(t);
  h.dsl.submit(sceneYaml('  - delay: 2m\n  - target: device.lamp1\n    set: { switch: true }\n', 'trigger:\n  intents: ["开灯"]\n'), 'agent', true);
  h.dsl.execute({ kind: 'scene', directiveId: 'dir-1', sceneId: SCENE_ID, version: 0, requestId: 'req-1', source: 'agent' });
  await advance(30000);
  assert.equal(h.receipts.length, 0, '第一次执行还在延时中');
  h.dsl.execute({ kind: 'scene', directiveId: 'dir-2', sceneId: SCENE_ID, version: 0, requestId: 'req-2', source: 'agent' });
  await flush();
  assert.equal(h.receipts.length, 1);
  assert.equal(h.receipts[0].reason, 'cancelled');
  assert.equal(h.receipts[0].directiveId, 'dir-1');
  h.fake.setState('lamp1', { switch: true });
  await waitFor(h, 2);
  assert.equal(h.receipts[1].status, 'succeeded');
  assert.equal(h.receipts[1].directiveId, 'dir-2');
});

test('TC-DSL-12 告知：四种告知方式；指令中的告知方式优先', async (t) => {
  const h = setup(t);
  const tts = await startStub((_request, res) => replyJson(res, 200, { ok: true }));
  const app = await startStub((_request, res) => replyJson(res, 200, { ok: true }));
  t.after(async () => {
    await tts.close();
    await app.close();
  });
  h.config.voice.url = `${tts.url}/tts`;
  h.config.push.url = `${app.url}/push`;
  const notifyScene = (notify: string): void => {
    h.dsl.submit(sceneYaml('  - target: device.lamp1\n    set: { switch: true }\n', `notify: ${notify}\ntrigger:\n  intents: ["开灯"]\n`), 'agent', true);
  };
  const run = async (directiveId: string, notifyOverride?: string): Promise<void> => {
    h.dsl.execute({ kind: 'scene', directiveId, sceneId: SCENE_ID, version: 0, requestId: directiveId, source: 'agent', ...(notifyOverride ? { notifyOverride: notifyOverride as 'push' } : {}) });
    h.fake.setState('lamp1', { switch: true });
    await waitFor(h, Number(directiveId.slice(4)));
  };
  notifyScene('none');
  await run('dir-1');
  notifyScene('passive');
  await run('dir-2');
  assert.equal(tts.requests.length + app.requests.length, 0, '不告知和只体现在设备状态上时不发通知');
  notifyScene('push');
  await run('dir-3');
  assert.equal(app.requests.length, 1, 'App 提示经 push.url 发送');
  assert.equal(tts.requests.length, 0);
  assert.equal((app.requests[0].json as { text: string }).text, '场景「客厅灯」已执行');
  notifyScene('voice');
  await run('dir-4');
  assert.equal(tts.requests.length, 1, '语音播报经 voice.url 发送');
  notifyScene('none');
  await run('dir-5', 'push');
  assert.equal(app.requests.length, 2, '指令中的告知方式优先于场景的 notify');
});

test('TC-DSL-13 预定时刻：到达时刻时向统一仲裁模块提交一次来源为 schedule 的请求', async (t) => {
  useFakeTime('2026-06-15T07:29:30+08:00');
  const dir = makeTempDir();
  const config = structuredClone(DEFAULT_CONFIG);
  const logger = new Logger(path.join(dir, 'logs'));
  const dsl = new DslModule({ dataDir: dir, config, logger, device: standardDevice(), notifier: new Notifier(config, logger.scoped('test'), nodeFetch), fetchImpl: nodeFetch });
  const requests: GateRequest[] = [];
  dsl.setGate({ request: async (request) => (requests.push(request), { requestId: request.requestId, decision: 'admit' }) });
  dsl.submit(sceneYaml('  - target: device.lamp1\n    set: { switch: true }\n', 'urgency: comfort\nnotify: voice\ntrigger:\n  schedule: ["07:30"]\n'), 'agent', true);
  dsl.start();
  t.after(async () => {
    await dsl.stop();
    await logger.close();
    removeDir(dir);
  });
  await advance(90000, 1000);
  assert.equal(requests.length, 1);
  assert.equal(requests[0].source, 'schedule');
  assert.equal(requests[0].sceneId, SCENE_ID);
  assert.equal(requests[0].urgency, 'comfort');
  assert.equal(requests[0].notify, 'voice');
  assert.deepEqual(requests[0].commands, [{ deviceId: 'lamp1', points: ['switch'] }]);
  assert.equal(requests[0].confirmed, false);
});

test('TC-DSL-14 单个设备的设置：按动作的执行方式执行，回执的格式与执行场景相同', async (t) => {
  const h = setup(t);
  h.dsl.execute({ kind: 'device', directiveId: 'dir-1', deviceId: 'lamp1', set: { switch: true, brightness: 60 }, requestId: 'req-9', source: 'agent' });
  h.fake.setState('lamp1', { switch: true, brightness: 60 });
  const receipt = await waitFor(h, 1);
  assert.deepEqual(Object.keys(receipt).sort(), ['directiveId', 'failures', 'finishedAt', 'reason', 'requestId', 'startedAt', 'status']);
  assert.equal(receipt.status, 'succeeded');
  assert.equal(receipt.requestId, 'req-9');
  assert.deepEqual(h.fake.calls, [{ deviceId: 'lamp1', set: { switch: true, brightness: 60 }, at: h.fake.calls[0]?.at }]);
});

test('TC-DSL-15 执行超时、设置超时、设备离线、索引文件损坏', async (t) => {
  {
    const h = setup(t);
    h.dsl.submit(sceneYaml('  - delay: 5m\n  - delay: 5m\n  - target: device.lamp1\n    set: { switch: true }\n', 'trigger:\n  intents: ["开灯"]\n'), 'agent', true);
    h.dsl.execute({ kind: 'scene', directiveId: 'dir-1', sceneId: SCENE_ID, version: 0, requestId: 'req-1', source: 'agent' });
    await advance(11 * 60000, 60000);
    assert.equal(h.receipts.length, 1);
    assert.equal(h.receipts[0].reason, 'timeout');
    assert.deepEqual(h.fake.calls, [], '超时后不再执行后面的步骤');
  }
  {
    const h = setup(t);
    h.fake.stuck.add('lamp1');
    h.dsl.execute({ kind: 'device', directiveId: 'dir-1', deviceId: 'lamp1', set: { switch: true }, requestId: 'req-1', source: 'agent' });
    await advance(4000);
    assert.deepEqual(h.receipts[0].failures, [{ deviceId: 'lamp1', point: 'switch', code: 'adapter_error' }], '设置超过 3 秒按适配器出错处理');
  }
  {
    const h = setup(t);
    h.fake.online.delete('lamp2');
    h.dsl.submit(sceneYaml('  - target: group.living_lamps\n    set: { switch: true }\n', 'trigger:\n  intents: ["开灯"]\n'), 'agent', true);
    h.fake.onControl = (deviceId, set) => {
      h.fake.setState(deviceId, set);
      return undefined;
    };
    h.dsl.execute({ kind: 'scene', directiveId: 'dir-1', sceneId: SCENE_ID, version: 0, requestId: 'req-1', source: 'agent' });
    const receipt = await waitFor(h, 1);
    assert.equal(receipt.status, 'partial');
    assert.deepEqual(receipt.failures, [{ deviceId: 'lamp2', point: 'switch', code: 'offline' }], '离线的设备计入失败');
    assert.equal(h.fake.calls.filter((call) => call.deviceId === 'lamp1').length, 1, '其他设备照常执行');
  }
  {
    useFakeTime();
    const dir = makeTempDir();
    fs.mkdirSync(path.join(dir, 'dsl'), { recursive: true });
    fs.writeFileSync(path.join(dir, 'dsl', 'index.json'), '{not json');
    const config = structuredClone(DEFAULT_CONFIG);
    const logger = new Logger(path.join(dir, 'logs'));
    const dsl = new DslModule({ dataDir: dir, config, logger, device: standardDevice(), notifier: new Notifier(config, logger.scoped('test'), nodeFetch), fetchImpl: nodeFetch });
    dsl.start();
    await dsl.stop();
    await logger.close();
    assert.equal(fs.existsSync(path.join(dir, 'dsl', 'index.json.bak')), true, '原文件被备份');
    assert.deepEqual(dsl.list(), []);
    removeDir(dir);
  }
});

test('TC-DSL-16 延时的上限和回读的一致性判断', async (t) => {
  const h = setup(t);
  const five = h.dsl.submit(sceneYaml('  - delay: 5m\n  - target: device.lamp1\n    set: { switch: true }\n', 'trigger:\n  intents: ["开灯"]\n'), 'agent', true);
  assert.equal(five.ok, true, '5 分钟的延时被接受');
  const six = h.dsl.submit(sceneYaml('  - delay: 6m\n  - target: device.lamp1\n    set: { switch: true }\n', 'trigger:\n  intents: ["开灯"]\n'), 'agent', true);
  assert.equal(six.ok, false);
  assert.ok(!six.ok && (six.errors ?? []).some((error) => error.code === 'bad_step' && error.field === 'steps[0].delay'));
  // 数值的差恰好是范围的 2% 视为一致；超过则不一致；没有取值范围时必须完全相等
  assert.equal(valuesConsistent(50, 52, 100), true);
  assert.equal(valuesConsistent(50, 52.01, 100), false);
  assert.equal(valuesConsistent(2, 2, undefined), true);
  assert.equal(valuesConsistent(2, 2.5, undefined), false);
  assert.equal(valuesConsistent(true, true, undefined), true);
  assert.equal(valuesConsistent('low', 'low', undefined), true);
  assert.equal(valuesConsistent('low', 'high', undefined), false);
  // 经过执行器：偏差恰好 2% 时不补发
  h.fake.onControl = (deviceId, set) => {
    h.fake.setState(deviceId, { brightness: 82 });
    return undefined;
  };
  h.dsl.execute({ kind: 'device', directiveId: 'dir-1', deviceId: 'lamp1', set: { brightness: 80 }, requestId: 'req-1', source: 'agent' });
  const receipt = await waitFor(h, 1);
  assert.equal(h.fake.calls.length, 1, '恰好 2% 视为一致，不补发');
  assert.equal(receipt.status, 'succeeded');
});

test('TC-DSL-17 场景标识中含有 ..、斜杠、大写字母时返回标识格式不对', async (t) => {
  const h = setup(t);
  for (const id of ['rule..lamp', 'rule.a/b.lamp', 'rule.Living.lamp', 'rule.living..', 'rule..']) {
    const result = h.dsl.submit(`id: ${id}\nname: x\ntrigger:\n  intents: ["开灯"]\nsteps:\n  - target: device.lamp1\n    set: { switch: true }\n`, 'agent', true);
    assert.equal(result.ok, false, id);
    assert.ok(!result.ok && (result.errors ?? []).some((error) => error.code === 'bad_id'), id);
  }
  const scenes = path.join(h.dir, 'dsl', 'scenes');
  assert.deepEqual(fs.existsSync(scenes) ? fs.readdirSync(scenes) : [], [], '不创建任何文件');
});

test('TC-DSL-18 性能：收到执行指令到开始执行第一步不超过 20 毫秒；静态检查 20 步的场景不超过 10 毫秒', async (t) => {
  const h = setup(t);
  const steps = Array.from({ length: 20 }, (_, i) => `  - target: device.lamp${(i % 2) + 1}\n    set: { brightness: ${i + 1} }\n`).join('');
  const text = sceneYaml(steps, 'trigger:\n  intents: ["开灯"]\n');
  const started = performance.now();
  const compiled = compileScene(text, h.dsl.compileContext());
  const compileMs = performance.now() - started;
  assert.equal(compiled.ok, true);
  assert.ok(compileMs <= 10, `静态检查耗时 ${compileMs.toFixed(2)} 毫秒`);
  h.dsl.submit(text, 'agent', true);
  h.receipts.length = 0;
  h.fake.onControl = (deviceId, set) => {
    h.fake.setState(deviceId, set);
    return undefined;
  };
  const before = performance.now();
  h.dsl.execute({ kind: 'scene', directiveId: 'dir-1', sceneId: SCENE_ID, version: 0, requestId: 'req-1', source: 'agent' });
  const firstMs = (h.fake.calls[0]?.at ?? Infinity) - before;
  assert.ok(firstMs <= 20, `到开始执行第一步耗时 ${firstMs.toFixed(2)} 毫秒`);
  await advance(60000, 1000);
  assert.equal(h.receipts[0].status, 'succeeded');
});

test('补充：执行记录写入日志，并带上涉及的房间', async (t) => {
  const h = setup(t);
  h.dsl.execute({ kind: 'device', directiveId: 'dir-1', deviceId: 'lamp1', set: { switch: true }, requestId: 'req-1', source: 'agent' });
  await waitFor(h, 1);
  await h.logger.flush();
  const records = h.logger.read(0, Date.now(), ['execution']);
  assert.equal(records.length, 1);
  assert.equal((records[0].data as { rooms: string[] }).rooms[0], 'living');
});
