// 主动服务引擎的单元测试：TC-PRO-01 至 TC-PRO-16。
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import type { GateReceipt } from '../../src/gate/types.ts';
import type { SimulatedFile } from '../../src/device/simulated.ts';
import { DEFAULTS_DIR, advance, flush, resetTimersAfterEach, useFakeTime } from '../helpers/harness.ts';
import { replyJson, startStub } from '../helpers/http-stub.ts';
import { HALLWAY_RULE, HALLWAY_SCENE, startMiniHub, type MiniHub, type MiniHubOptions } from '../helpers/mini-hub.ts';

resetTimersAfterEach();

async function hub(t: { after(fn: () => unknown): void }, options: MiniHubOptions = {}, startAt = '2026-06-15T14:00:00+08:00'): Promise<MiniHub> {
  useFakeTime(startAt);
  const h = await startMiniHub(options);
  t.after(() => h.dispose());
  return h;
}

function signal(h: MiniHub, key: string): unknown {
  return h.proactive.snapshot([key])[0]?.value;
}

function records(h: MiniHub, kind: string): Record<string, unknown>[] {
  return h.logger.read(0, Date.now() + 1, [kind]).map((record) => record.data);
}

function proposals(h: MiniHub): number {
  return h.gateRequests.filter((request) => request.source === 'proactive').length;
}

/** 读门磁：open 为 true 相当于门打开 */
function door(h: MiniHub, open: boolean): void {
  h.simulated.setState('door.hallway', { open });
}

/** 默认的模拟设备描述，可以再加几台设备 */
function description(extraDevices: SimulatedFile['devices'] = []): SimulatedFile {
  const base = JSON.parse(fs.readFileSync(path.join(DEFAULTS_DIR, 'device', 'simulated-devices.json'), 'utf8')) as SimulatedFile;
  return { ...base, devices: [...base.devices, ...extraDevices] };
}

const radar = (deviceId: string, room: string): SimulatedFile['devices'][number] => ({ deviceId, name: deviceId, type: 'radar', room, properties: [{ name: 'presence', type: 'boolean', signal: 'presence' }], functionPoints: [], events: [] });
const camera = (deviceId: string, room: string): SimulatedFile['devices'][number] => ({ deviceId, name: deviceId, type: 'camera', room, properties: [{ name: 'switch', type: 'boolean' }], functionPoints: [{ name: 'switch', type: 'boolean', reversible: true, intrusion: 'none', privacy: true }], events: [] });

test('TC-PRO-01 设备信号：房间里只要有一台设备上报有人，这个房间的信号就是有人', async (t) => {
  const h = await hub(t, { description: description([radar('radar2.study', 'study')]) });
  assert.equal(signal(h, 'room.study.presence'), '无人');
  h.simulated.setState('radar.study', { presence: true });
  assert.equal(signal(h, 'room.study.presence'), '有人');
  h.simulated.setState('radar.study', { presence: false });
  assert.equal(signal(h, 'room.study.presence'), '无人');
  h.simulated.setState('radar2.study', { presence: true });
  assert.equal(signal(h, 'room.study.presence'), '有人', '另一台设备上报有人时，房间里就是有人');
  h.simulated.setState('radar.study', { presence: true });
  assert.equal(signal(h, 'room.study.presence'), '有人');
});

test('TC-PRO-02 有效期：来源是设备的信号，超过 10 分钟没有刷新后读取为空', async (t) => {
  const h = await hub(t, { refreshMs: 3600000 });
  h.simulated.setState('light.hallway', { switch: true });
  assert.equal(signal(h, 'device.light.hallway.switch'), true);
  await advance(10 * 60000 - 1000, 30000);
  assert.equal(signal(h, 'device.light.hallway.switch'), true, '10 分钟之内仍然能读到');
  await advance(2000);
  assert.equal(signal(h, 'device.light.hallway.switch'), undefined, '超过 10 分钟没有刷新后读取为空');
});

test('TC-PRO-03 规则信号的保持时间：条件全部满足但保持时间不足时值为 false，保持满 holdMs 后变为 true', async (t) => {
  const h = await hub(t);
  assert.equal(h.dsl.submitRule('key: study_occupied\nname: 书房有人\nall:\n  - room.study.presence == 有人\nhold: 2m\n').ok, true);
  h.simulated.setState('radar.study', { presence: true });
  assert.equal(h.proactive.engine.get('study_occupied')?.value, false);
  await advance(119000, 1000);
  assert.equal(h.proactive.engine.get('study_occupied')?.value, false, '保持的时间不足');
  await advance(3000, 1000);
  assert.equal(h.proactive.engine.get('study_occupied')?.value, true, '定时检查使保持时间已满的规则信号生效');
  assert.equal(signal(h, 'study_occupied'), true, '规则信号也在情境表中');
});

test('TC-PRO-04 规则信号的嵌套：规则信号引用另一个规则信号时，后者变化后前者被重新计算', async (t) => {
  const h = await hub(t);
  h.dsl.submitRule('key: study_occupied\nname: 书房有人\nall:\n  - room.study.presence == 有人\n');
  h.dsl.submitRule('key: study_busy\nname: 书房有人在使用\nall:\n  - study_occupied == true\n');
  h.simulated.setState('radar.study', { presence: true });
  assert.equal(h.proactive.engine.get('study_occupied')?.value, true);
  assert.equal(h.proactive.engine.get('study_busy')?.value, true, '后者变化后前者被重新计算');
  h.simulated.setState('radar.study', { presence: false });
  assert.equal(h.proactive.engine.get('study_busy')?.value, false);
});

test('TC-PRO-05 冷却与次数上限：10 分钟内只提议一次，每小时最多 6 次，紧急程度为 safety 的场景不受限制', async (t) => {
  const h = await hub(t, { config: { sceneCooldownMs: 600000 } });
  h.dsl.submitRule(HALLWAY_RULE);
  h.dsl.submit(HALLWAY_SCENE, 'agent', true);
  door(h, true);
  assert.equal(proposals(h), 1);
  door(h, false);
  await advance(60000);
  door(h, true);
  assert.equal(proposals(h), 1, '10 分钟内第二次触发不提议');
  await advance(10 * 60000);
  door(h, false);
  await advance(1000);
  door(h, true);
  assert.equal(proposals(h), 2, '过了冷却时间可以再次提议');

  // 把冷却时间改小，一小时内在同一个场景上触发 7 次
  const quick = await hub(t, { config: { sceneCooldownMs: 1000 } });
  quick.dsl.submitRule(HALLWAY_RULE);
  quick.dsl.submit(HALLWAY_SCENE, 'agent', true);
  quick.dsl.submit('id: rule.hallway.alarm\nname: 门长时间开着\nurgency: safety\ntrigger:\n  segment: hallway_door_open\nsteps:\n  - target: device.light.hallway\n    set: { brightness: 100 }\n', 'agent', true);
  for (let i = 0; i < 7; i += 1) {
    door(quick, true);
    await advance(65000, 5000);
    door(quick, false);
    await advance(1000);
  }
  const byScene = quick.gateRequests.filter((request) => request.source === 'proactive');
  assert.equal(byScene.filter((request) => request.sceneId === 'rule.hallway.light_on').length, 6, '一小时内最多提议 6 次');
  assert.equal(byScene.filter((request) => request.sceneId === 'rule.hallway.alarm').length, 7, '紧急程度为 safety 的场景提议 7 次');
});

test('TC-PRO-06 进入与退出：enter 只在规则信号由 false 变为 true 时提议，exit 只在由 true 变为 false 时提议', async (t) => {
  const h = await hub(t);
  h.dsl.submitRule(HALLWAY_RULE);
  h.dsl.submit(HALLWAY_SCENE, 'agent', true);
  h.dsl.submit('id: rule.hallway.light_off\nname: 门关灯灭\ntrigger:\n  segment: hallway_door_open\n  phase: exit\nsteps:\n  - target: device.light.hallway\n    set: { switch: false }\n', 'agent', true);
  door(h, true);
  assert.deepEqual(h.gateRequests.map((request) => request.sceneId), ['rule.hallway.light_on']);
  door(h, false);
  assert.deepEqual(h.gateRequests.map((request) => request.sceneId), ['rule.hallway.light_on', 'rule.hallway.light_off']);
  // 再报告一次相同的值：不变化，不提议
  h.simulated.setState('door.hallway', { open: false });
  assert.equal(h.gateRequests.length, 2);
});

const arrive = (h: MiniHub, room: string): void => {
  const id = room === 'kitchen' ? 'radar.kitchen2' : `radar.${room}`;
  h.simulated.setState(id, { presence: true });
};

test('TC-PRO-07 行为识别的条件：五种情况都不发送识别请求', async (t) => {
  // 1. 没有配置识别服务的地址
  const plain = await hub(t);
  plain.dsl.submitRule('key: study_reading\nname: 读书\nall:\n  - room.study.presence == 有人\n  - room.study.activity == 读书\n');
  arrive(plain, 'study');
  await flush();
  assert.equal(plain.proactive.engine.get('study_reading')?.value, false, '活动未知时规则信号保持为 false');

  // 其余四种情况
  let mode: 'ok' | 'hang' = 'ok';
  const vlm = await startStub((_request, res) => {
    if (mode === 'hang') return undefined;
    return replyJson(res, 200, { activity: '读书', confidence: 0.9 });
  });
  t.after(() => vlm.close());
  const h = await hub(t, {
    description: description([radar('radar.living', 'living'), camera('camera.living', 'living'), radar('radar.bedroom', 'bedroom')]),
    config: { vlm: { url: `${vlm.url}/recognize` } },
  });
  for (const room of ['study', 'living', 'bedroom']) {
    h.dsl.submitRule(`key: ${room}_reading\nname: ${room} 读书\nall:\n  - room.${room}.presence == 有人\n  - room.${room}.activity == 读书\n`);
  }
  arrive(h, 'bedroom');
  await flush();
  assert.equal(vlm.requests.length, 0, '房间里没有摄像头时不发请求');
  arrive(h, 'study');
  await flush();
  await h.proactive.perception.idle();
  assert.equal(vlm.requests.length, 1);
  h.proactive.table.delete('room.study.activity');
  h.simulated.setState('radar.study', { presence: false });
  arrive(h, 'study');
  await flush();
  assert.equal(vlm.requests.length, 1, '这个房间 5 分钟内请求过');
  // 过了 5 分钟：定时检查会再次请求这个房间，这次让识别服务不响应
  mode = 'hang';
  await advance(5 * 60000 + 2000, 1000);
  assert.equal(vlm.requests.length, 2);
  arrive(h, 'living');
  await flush();
  assert.equal(vlm.requests.length, 2, '已有一个识别请求在进行');
  mode = 'ok';
});

test('TC-PRO-08 识别结果：置信度 0.6 写入活动信号，0.59 不写入；连续失败 3 次后进入 10 分钟的静默期', async (t) => {
  let answer: unknown = { activity: '读书', confidence: 0.6 };
  let status = 200;
  const vlm = await startStub((_request, res) => replyJson(res, status, answer));
  const h = await hub(t, {
    description: description([radar('radar.living', 'living'), camera('camera.living', 'living'), radar('radar.kitchen2', 'kitchen'), camera('camera.kitchen', 'kitchen'), radar('radar.bedroom', 'bedroom'), camera('camera.bedroom', 'bedroom')]),
    config: { vlm: { url: `${vlm.url}/recognize` } },
  });
  t.after(() => vlm.close());
  for (const room of ['study', 'living', 'kitchen', 'bedroom']) {
    h.dsl.submitRule(`key: ${room}_reading\nname: ${room} 读书\nall:\n  - room.${room}.presence == 有人\n  - room.${room}.activity == 读书\n`);
  }
  /** 让某人离开房间再回来，触发一次重新计算 */
  const reenter = async (room: string): Promise<void> => {
    const id = room === 'kitchen' ? 'radar.kitchen2' : `radar.${room}`;
    h.simulated.setState(id, { presence: false });
    h.simulated.setState(id, { presence: true });
    await flush();
    await h.proactive.perception.idle();
  };
  arrive(h, 'study');
  await flush();
  await h.proactive.perception.idle();
  assert.equal(signal(h, 'room.study.activity'), '读书', '置信度恰好是 0.6 时写入');

  answer = { activity: '观影', confidence: 0.59 };
  await reenter('living');
  assert.equal(signal(h, 'room.living.activity'), undefined, '置信度低于 0.6 时不写入');

  status = 500;
  await reenter('kitchen');
  await reenter('bedroom');
  await advance(5 * 60000 + 1000, 10000);
  await reenter('study');
  assert.equal(vlm.requests.length, 5, 'study 隔了 5 分钟以上，可以再次请求');
  assert.equal(h.proactive.perception.inQuietPeriod(), true, '连续失败 3 次后进入静默期');
  h.proactive.table.delete('room.living.activity');
  await reenter('living');
  assert.equal(vlm.requests.length, 5, '静默期内不发送识别请求');
  await advance(10 * 60000 + 1000, 10000);
  status = 200;
  answer = { activity: '观影', confidence: 0.8 };
  h.proactive.table.delete('room.living.activity');
  await reenter('living');
  assert.equal(signal(h, 'room.living.activity'), '观影', '静默期结束后恢复');
});

test('TC-PRO-09 识别不阻塞：发出识别请求后本次计算立即结束；活动信号写入后规则信号被重新计算', async (t) => {
  let release: (() => void) | undefined;
  const vlm = await startStub(
    (_request, res) =>
      new Promise<void>((resolve) => {
        release = () => {
          replyJson(res, 200, { activity: '读书', confidence: 0.87 });
          resolve();
        };
      }),
  );
  const h = await hub(t, { config: { vlm: { url: `${vlm.url}/recognize` } } });
  t.after(() => vlm.close());
  h.dsl.submitRule('key: study_reading\nname: 读书\nall:\n  - room.study.presence == 有人\n  - room.study.activity == 读书\n');
  h.dsl.submit('id: rule.study.reading_light\nname: 阅读灯光\nurgency: comfort\ntrigger:\n  segment: study_reading\nsteps:\n  - target: device.light.study\n    set: { switch: true, brightness: 80 }\n', 'agent', true);
  const started = performance.now();
  arrive(h, 'study');
  const elapsed = performance.now() - started;
  assert.ok(elapsed <= 10, `信号写入到评估完成用了 ${elapsed.toFixed(2)} 毫秒`);
  await flush();
  assert.equal(vlm.requests.length, 1, '识别请求是异步发出的');
  assert.equal(proposals(h), 0, '结果返回之前没有提议');
  release?.();
  await h.proactive.perception.idle();
  await flush();
  assert.equal(signal(h, 'room.study.activity'), '读书');
  assert.equal(h.proactive.engine.get('study_reading')?.value, true, '活动信号写入后规则信号被重新计算');
  assert.equal(proposals(h), 1);
});

test('TC-PRO-10 提议：设备、功能点、两个标记与场景一致；收到改期后在建议的时间之前不再提议', async (t) => {
  const h = await hub(t);
  h.dsl.submitRule(HALLWAY_RULE);
  h.dsl.submit('id: rule.test.flags\nname: 带标记的场景\nurgency: convenience\nnotify: push\ntrigger:\n  segment: hallway_door_open\nsteps:\n  - target: device.lock.front\n    set: { locked: false }\n  - target: device.camera.study\n    set: { switch: true }\n', 'agent', true);
  door(h, true);
  await flush();
  const request = h.gateRequests[0];
  assert.ok(request);
  assert.deepEqual(request.commands, [
    { deviceId: 'camera.study', points: ['switch'] },
    { deviceId: 'lock.front', points: ['locked'] },
  ]);
  assert.equal(request.irreversible, true);
  assert.equal(request.touchesPrivacy, true);
  assert.equal(request.notify, 'push');
  assert.equal(request.urgency, 'convenience');
  assert.equal(request.confirmed, false);
  assert.deepEqual(Object.keys(request.evidence ?? {}), ['device.door.hallway.open']);
  assert.equal(request.evidence!['device.door.hallway.open']!.value, true);
  assert.equal(records(h, 'proposal').length, 1);

  // 改期：房间里有人在睡眠，便利类的请求得分不足
  const night = await hub(t, { config: { sceneCooldownMs: 60000 }, description: description([radar('radar.living', 'living')]) });
  night.dsl.submitRule('key: living_occupied\nname: 客厅有人\nall:\n  - room.living.presence == 有人\n');
  night.dsl.submit('id: rule.living.soft_light\nname: 柔和灯光\nurgency: convenience\nnotify: passive\ntrigger:\n  segment: living_occupied\nsteps:\n  - target: device.light.living\n    set: { switch: true }\n', 'agent', true);
  night.proactive.table.set('room.living.activity', '睡眠', { source: 'perception' });
  const recompute = (): void => {
    night.proactive.evaluator.evaluate(undefined);
  };
  night.proactive.table.set('room.living.presence', '有人', { source: 'device' });
  recompute();
  await flush();
  assert.equal(proposals(night), 1);
  assert.ok(records(night, 'gate_receipt').some((record) => record.decision === 'reschedule'), '主动服务来源得分不足时改期');
  // 冷却时间只有 1 分钟：2 分钟后再触发，仍然不提议
  night.proactive.table.set('room.living.presence', '无人', { source: 'device' });
  recompute();
  await advance(2 * 60000, 5000);
  night.proactive.table.set('room.living.presence', '有人', { source: 'device' });
  recompute();
  await flush();
  assert.equal(proposals(night), 1, '在建议的时间之前不再提议');
  // 10 分钟之后可以再提议
  night.proactive.table.set('room.living.presence', '无人', { source: 'device' });
  recompute();
  await advance(9 * 60000, 10000);
  night.proactive.table.set('room.living.presence', '有人', { source: 'device' });
  recompute();
  await flush();
  assert.equal(proposals(night), 2);
});

test('TC-PRO-11 反馈：四种事件各产生对应的日志记录', async (t) => {
  const h = await hub(t, { config: { sceneCooldownMs: 60000 } });
  h.dsl.submitRule(HALLWAY_RULE);
  h.dsl.submit(HALLWAY_SCENE, 'agent', true);
  const openWindow = async (): Promise<string> => {
    const before = h.proactive.feedback.windows().length;
    door(h, true);
    await advance(5000, 250);
    assert.equal(h.proactive.feedback.windows().length, before + 1, '执行成功后打开反馈窗口');
    const window = h.proactive.feedback.windows()[h.proactive.feedback.windows().length - 1];
    door(h, false);
    await advance(60000, 5000);
    return window.proposalId;
  };
  // 到期时没有任何记录：默认接受
  const first = await openWindow();
  await advance(10 * 60000 + 1000, 10000);
  assert.ok(records(h, 'feedback_accepted_default').some((record) => record.proposalId === first));
  // 窗口有效期内有人手动改动了设备：隐式负反馈
  const second = await openWindow();
  h.simulated.setState('light.hallway', { switch: false });
  assert.ok(records(h, 'feedback_implicit_negative').some((record) => record.proposalId === second && record.deviceId === 'light.hallway' && record.prev === true && record.value === false));
  assert.equal(h.proactive.feedback.windows().length, 0, '记录之后关闭这个窗口');
  // 显式反馈
  const third = await openWindow();
  h.proactive.recordExplicitFeedback('owner', '有点刺眼', 'negative', 'hallway');
  assert.ok(records(h, 'feedback_explicit').some((record) => record.proposalId === third && record.memberId === 'owner' && record.sentiment === 'negative'));
  assert.equal(h.proactive.feedback.windows().length, 0);
  // 找不到窗口时只写日志，提议编号为空
  h.proactive.recordExplicitFeedback('guest', '不错', 'positive');
  assert.ok(records(h, 'feedback_explicit').some((record) => record.proposalId === '' && record.memberId === 'guest'));
});

test('TC-PRO-11b 反馈窗口最多同时打开 8 个', async (t) => {
  const admitted: GateReceipt[] = [];
  const h = await hub(t, {
    gateHook: async (request) => {
      const receipt: GateReceipt = { requestId: request.requestId, decision: 'admit' };
      admitted.push(receipt);
      return receipt;
    },
  });
  h.dsl.submitRule(HALLWAY_RULE);
  for (let i = 0; i < 9; i += 1) {
    h.dsl.submit(`id: rule.hallway.scene_${i}\nname: 场景 ${i}\nurgency: safety\ntrigger:\n  segment: hallway_door_open\nsteps:\n  - target: device.light.hallway\n    set: { brightness: ${i + 1} }\n`, 'agent', true);
  }
  door(h, true);
  assert.equal(admitted.length, 9);
  for (const receipt of admitted) h.proactive.handleReceipt({ directiveId: 'dir', requestId: receipt.requestId, status: 'succeeded', failures: [], startedAt: 0, finishedAt: 0 });
  assert.equal(h.proactive.feedback.windows().length, 8, '最多打开 8 个窗口');
});

test('TC-PRO-12 成员位置：调用 setMemberRoom 后能读到该成员的位置，60 分钟后消失', async (t) => {
  const h = await hub(t);
  h.proactive.setMemberRoom('owner', 'study');
  assert.equal(signal(h, 'member.owner.room'), 'study');
  await advance(59 * 60000, 60000);
  assert.equal(signal(h, 'member.owner.room'), 'study');
  await advance(2 * 60000, 60000);
  assert.equal(signal(h, 'member.owner.room'), undefined);
});

test('TC-PRO-13 规则引用了不存在的信号、调用仲裁出错、超过 3 秒没有回执、重新启动', async (t) => {
  {
    // 规则的条件引用了运行时不存在的信号：按条件不满足处理，写警告日志
    const h = await hub(t);
    h.dsl.submitRule('key: owner_in_study\nname: 所有者在书房\nall:\n  - member.owner.room == study\n');
    h.dsl.submit('id: rule.study.owner_light\nname: 所有者的灯\ntrigger:\n  segment: owner_in_study\nsteps:\n  - target: device.light.study\n    set: { switch: true }\n', 'agent', true);
    h.proactive.tick();
    assert.equal(h.proactive.engine.get('owner_in_study')?.value, false);
    assert.ok(records(h, 'warn').some((record) => record.rule === 'owner_in_study' && record.signal === 'member.owner.room'));
    h.proactive.setMemberRoom('owner', 'study');
    assert.equal(h.proactive.engine.get('owner_in_study')?.value, true, '信号出现后条件满足');
  }
  {
    // 调用统一仲裁模块时出错：写错误日志，冷却时间照常计算
    let calls = 0;
    const h = await hub(t, {
      gateHook: async () => {
        calls += 1;
        throw new Error('仲裁模块出错了');
      },
    });
    h.dsl.submitRule(HALLWAY_RULE);
    h.dsl.submit(HALLWAY_SCENE, 'agent', true);
    door(h, true);
    await flush();
    assert.equal(calls, 1);
    assert.ok(records(h, 'error').some((record) => String(record.message).includes('调用统一仲裁模块时出错')));
    door(h, false);
    await advance(1000);
    door(h, true);
    assert.equal(calls, 1, '冷却时间照常计算，冷却期内不再提议');
  }
  {
    // 超过 3 秒没有收到仲裁回执：放弃这个提议
    const h = await hub(t, { gateHook: () => new Promise<GateReceipt>(() => undefined) });
    h.dsl.submitRule(HALLWAY_RULE);
    h.dsl.submit(HALLWAY_SCENE, 'agent', true);
    door(h, true);
    await advance(3000, 500);
    assert.ok(records(h, 'error').some((record) => String(record.message).includes('没有按时回执')));
  }
  {
    // 重新启动后，规则的定义和触发方式被重新登记
    const h = await hub(t);
    h.dsl.submitRule(HALLWAY_RULE);
    h.dsl.submit(HALLWAY_SCENE, 'agent', true);
    await h.proactive.stop();
    await h.dsl.stop();
    h.dsl.start();
    h.proactive.start();
    h.dsl.syncTriggers();
    assert.equal(h.proactive.engine.list().length, 1);
    assert.equal(h.proactive.evaluator.registrations().length, 1);
    assert.equal(h.proactive.snapshot().some((entry) => entry.key === 'home.mode'), true, '情境表重新建立');
  }
});

test('TC-PRO-14 每到整点，已提议的次数清零', async (t) => {
  const h = await hub(t, { config: { sceneCooldownMs: 1000 } }, '2026-06-15T14:59:30+08:00');
  h.dsl.submitRule(HALLWAY_RULE);
  h.dsl.submit(HALLWAY_SCENE, 'agent', true);
  door(h, true);
  assert.equal(proposals(h), 1);
  await advance(30000, 5000);
  door(h, false);
  await advance(1000);
  door(h, true);
  assert.equal(proposals(h), 2, '过了整点，次数从零开始计算');
  assert.equal(h.proactive.evaluator.hourlyCount(), 1);
});

test('TC-PRO-15 性能：信号写入到评估完成、100 个场景 50 个规则信号时的一次定时检查、常驻内存', async (t) => {
  const h = await hub(t);
  h.dsl.submitRule(HALLWAY_RULE);
  for (let i = 0; i < 50; i += 1) {
    h.dsl.submitRule(`key: rule_${i}\nname: 规则 ${i}\nall:\n  - device.door.hallway.open == true\n`);
  }
  for (let i = 0; i < 100; i += 1) {
    h.dsl.submit(`id: rule.perf.scene_${i}\nname: 场景 ${i}\ntrigger:\n  segment: hallway_door_open\nsteps:\n  - target: device.light.hallway\n    set: { brightness: ${(i % 100) + 1} }\n`, 'agent', true);
  }
  const heapBefore = process.memoryUsage().heapUsed;
  const writeStart = performance.now();
  door(h, true);
  const writeMs = performance.now() - writeStart;
  assert.ok(writeMs <= 10, `信号写入到评估完成用了 ${writeMs.toFixed(2)} 毫秒`);
  const tickStart = performance.now();
  h.proactive.tick();
  const tickMs = performance.now() - tickStart;
  assert.ok(tickMs <= 50, `一次定时检查用了 ${tickMs.toFixed(2)} 毫秒`);
  const heapDelta = process.memoryUsage().heapUsed - heapBefore;
  if (global.gc) assert.ok(heapDelta <= 30 * 1024 * 1024, `常驻内存增加了 ${(heapDelta / 1024 / 1024).toFixed(1)} MB`);
});

test('TC-PRO-16 信号的命名与上下文：空间、人员、设备和事件参数', async (t) => {
  const fallCamera: SimulatedFile['devices'][number] = {
    deviceId: 'camera.living',
    name: '客厅摄像头',
    type: 'camera',
    room: 'living',
    properties: [{ name: 'switch', type: 'boolean' }],
    functionPoints: [{ name: 'switch', type: 'boolean', reversible: true, intrusion: 'none', privacy: true }],
    events: [{ name: 'fallDetected', params: [{ name: 'confidence', type: 'number', required: false }] }],
  };
  const h = await hub(t, { description: description([fallCamera]) });

  // 设备属性：房间级信号 room.<房间>.<量> 和设备信号 device.<设备标识>.<属性名> 各带上下文
  h.simulated.setState('radar.study', { presence: true });
  const roomSignal = h.proactive.snapshot(['room.study.presence'])[0];
  assert.equal(roomSignal?.value, '有人');
  assert.deepEqual(roomSignal?.context, { room: 'study' });
  const deviceSignal = h.proactive.snapshot(['device.radar.study.presence'])[0];
  assert.deepEqual(deviceSignal?.context, { room: 'study', deviceId: 'radar.study' });
  assert.equal(h.proactive.snapshot(['presence.study']).length, 0, '旧写法不再产生信号');

  // 设备事件：事件参数放进 params，房间和设备来自设备登记
  h.simulated.emitEvent('camera.living', 'fallDetected', { confidence: 0.9 });
  const eventSignal = h.proactive.snapshot(['device.camera.living.fallDetected'])[0];
  assert.equal(eventSignal?.value, true);
  assert.deepEqual(eventSignal?.context, { room: 'living', deviceId: 'camera.living', params: { confidence: 0.9 } });

  // 成员位置：context 带空间和人员
  h.proactive.setMemberRoom('owner', 'study');
  assert.deepEqual(h.proactive.snapshot(['member.owner.room'])[0]?.context, { room: 'study', memberId: 'owner' });

  // 定时检查刷新确认时间时，上下文不丢
  await advance(60000, 60000);
  assert.deepEqual(h.proactive.snapshot(['room.study.presence'])[0]?.context, { room: 'study' });
});
