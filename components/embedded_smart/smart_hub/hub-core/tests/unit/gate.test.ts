// 统一仲裁模块的单元测试：TC-GATE-01 至 TC-GATE-14。
import test from 'node:test';
import assert from 'node:assert/strict';
import path from 'node:path';
import type { Directive, SignalEntry, SituationReader } from '../../src/common/types.ts';
import { DEFAULT_CONFIG } from '../../src/common/config.ts';
import { Logger } from '../../src/common/log.ts';
import { GUEST_ID, MemberRegistry, type MemberFile } from '../../src/common/members.ts';
import { IdGenerator } from '../../src/common/ids.ts';
import { GateModule, type GateRequestInput } from '../../src/gate/gate-module.ts';
import { membersAtHome } from '../../src/gate/safety.ts';
import type { GateReceipt } from '../../src/gate/types.ts';
import { advance, makeTempDir, removeDir, resetTimersAfterEach, useFakeTime } from '../helpers/harness.ts';
import { FakeDevice, lamp } from '../helpers/fake-device.ts';

resetTimersAfterEach();

const MEMBERS: MemberFile = {
  formatVersion: 1,
  members: [
    { memberId: 'owner', name: '所有者', role: 'OWNER', identify: {} },
    { memberId: 'admin', name: '管理员', role: 'ADMIN', identify: {} },
    { memberId: 'member', name: '成员', role: 'MEMBER', identify: {} },
    { memberId: 'share', name: '分享用户', role: 'SHARE', identify: {} },
  ],
  vulnerable: false,
};

interface Harness {
  gate: GateModule;
  fake: FakeDevice;
  config: typeof DEFAULT_CONFIG;
  logger: Logger;
  executed: Directive[];
  signals: Map<string, Partial<SignalEntry>>;
  reads: () => number;
}

function setup(t: { after(fn: () => unknown): void }, options: { vulnerable?: boolean; provider?: boolean; broken?: boolean } = {}): Harness {
  useFakeTime();
  const dir = makeTempDir();
  const logger = new Logger(path.join(dir, 'logs'));
  const config = structuredClone(DEFAULT_CONFIG);
  const fake = new FakeDevice()
    .add(lamp('lamp1', 'living'))
    .add(lamp('lamp2', 'study'))
    .add({
      deviceId: 'door.living',
      room: 'living',
      properties: [{ name: 'open', type: 'boolean' }, { name: 'locked', type: 'boolean' }],
      functionPoints: [{ name: 'locked', type: 'boolean', reversible: false, intrusion: 'physical', privacy: false }],
    })
    .add({
      deviceId: 'camera.study',
      room: 'study',
      properties: [{ name: 'switch', type: 'boolean' }],
      functionPoints: [{ name: 'switch', type: 'boolean', reversible: true, intrusion: 'none', privacy: true }],
    })
    .add({
      deviceId: 'robot.living',
      room: 'living',
      properties: [{ name: 'run', type: 'boolean' }],
      functionPoints: [{ name: 'run', type: 'boolean', reversible: true, intrusion: 'physical', privacy: false }],
    });
  const members = new MemberRegistry({ ...MEMBERS, vulnerable: options.vulnerable ?? false });
  const executed: Directive[] = [];
  const signals = new Map<string, Partial<SignalEntry>>();
  let readCount = 0;
  const reader: SituationReader = (query) => {
    readCount += 1;
    if (options.broken) throw new Error('情境读取失败');
    return [...signals.entries()]
      .filter(([key]) => (query.keys ? query.keys.includes(key) : query.prefix ? key.startsWith(query.prefix) : true))
      .map(([key, entry]) => ({ key, value: entry.value!, source: entry.source ?? 'device', since: 1, updatedAt: Date.now(), confidence: 1, ttl: entry.ttl ?? Infinity, ...entry }));
  };
  const gate = new GateModule({
    getCapability: (deviceId) => fake.getCapability(deviceId),
    getDevice: (deviceId) => fake.getDevice(deviceId),
    members,
    isVulnerable: () => members.isVulnerable(),
    execute: (directive) => {
      executed.push(directive);
    },
    log: logger.scoped('gate'),
    ids: new IdGenerator(),
    config,
  });
  if (options.provider !== false) gate.setSituationProvider(reader);
  t.after(async () => {
    await logger.close();
    removeDir(dir);
  });
  return { gate, fake, config, logger, executed, signals, reads: () => readCount };
}

const lampOn = (extra: Partial<GateRequestInput> = {}): GateRequestInput => ({
  source: 'proactive',
  sceneId: 'rule.living.lamp_on',
  urgency: 'comfort',
  notify: 'passive',
  commands: [{ deviceId: 'lamp1', points: ['switch'], set: { switch: true } }],
  irreversible: false,
  touchesPrivacy: false,
  confirmed: false,
  ...extra,
});

/** 让某个房间有人，并在做什么 */
function occupy(h: Harness, room: string, activity?: string): void {
  h.signals.set(`room.${room}.presence`, { value: '有人' });
  if (activity) h.signals.set(`room.${room}.activity`, { value: activity, source: 'perception' });
  else h.signals.delete(`room.${room}.activity`);
}

test('TC-GATE-01 不可逆功能点：各种来源和确认人的结果', async (t) => {
  const h = setup(t);
  const unlock = (extra: Partial<GateRequestInput> = {}): GateRequestInput =>
    lampOn({ sceneId: undefined, urgency: 'convenience', commands: [{ deviceId: 'door.living', points: ['locked'], set: { locked: false } }], ...extra });
  for (const source of ['proactive', 'schedule'] as const) {
    const receipt = await h.gate.request(unlock({ source }));
    assert.equal(receipt.decision, 'reject', source);
    assert.equal(receipt.reason, 'irreversible', source);
  }
  const unconfirmed = await h.gate.request(unlock({ source: 'agent', memberId: 'owner' }));
  assert.equal(unconfirmed.decision, 'confirm_required');
  assert.equal(unconfirmed.reason, 'irreversible');
  for (const memberId of ['owner', 'admin']) {
    const receipt = await h.gate.request(unlock({ source: 'agent', memberId, confirmed: true, sceneId: undefined }));
    assert.equal(receipt.decision, 'admit', memberId);
  }
  for (const memberId of ['member', 'share']) {
    const receipt = await h.gate.request(unlock({ source: 'agent', memberId, confirmed: true }));
    assert.equal(receipt.decision, 'reject', memberId);
    assert.equal(receipt.reason, 'not_permitted', memberId);
  }
  assert.equal(h.executed.length, 2, '只有所有者和管理员确认的两次被执行');
});

test('TC-GATE-02 摄像与麦克风：家中有非所有者成员时拒绝，只有所有者时通过', async (t) => {
  const h = setup(t);
  const camera = (extra: Partial<GateRequestInput> = {}): GateRequestInput =>
    lampOn({ sceneId: 'rule.study.camera_on', urgency: 'convenience', commands: [{ deviceId: 'camera.study', points: ['switch'], set: { switch: true } }], ...extra });
  h.signals.set('member.member.room', { value: 'study', source: 'identity', ttl: 3600000 });
  const rejected = await h.gate.request(camera());
  assert.equal(rejected.decision, 'reject');
  assert.equal(rejected.reason, 'privacy');
  h.signals.clear();
  h.signals.set('member.owner.room', { value: 'living', source: 'identity', ttl: 3600000 });
  const admitted = await h.gate.request(camera());
  assert.equal(admitted.decision, 'admit');
  // Agent 自己开启摄像头不受这条限制
  h.signals.set('member.member.room', { value: 'study', source: 'identity', ttl: 3600000 });
  const byAgent = await h.gate.request(camera({ source: 'agent', memberId: 'owner', confirmed: true }));
  assert.equal(byAgent.decision, 'admit');
});

test('TC-GATE-03 不存在的设备或功能点：返回 unknown_command，不下发执行指令', async (t) => {
  const h = setup(t);
  const unknownDevice = await h.gate.request(lampOn({ commands: [{ deviceId: 'ghost', points: ['switch'] }] }));
  assert.equal(unknownDevice.decision, 'reject');
  assert.equal(unknownDevice.reason, 'unknown_command');
  const unknownPoint = await h.gate.request(lampOn({ commands: [{ deviceId: 'lamp1', points: ['color'] }] }));
  assert.equal(unknownPoint.reason, 'unknown_command');
  const empty = await h.gate.request(lampOn({ commands: [] }));
  assert.equal(empty.reason, 'unknown_command');
  assert.deepEqual(h.executed, []);
});

test('TC-GATE-04 准入得分：4.2 节算例表中的七行', async (t) => {
  const h = setup(t);
  const rows: { name: string; urgency: 'comfort' | 'convenience'; notify: 'passive' | 'voice'; activity?: string; device?: string; scores: number[]; decision: GateReceipt['decision'] | 'ask'; reason?: string }[] = [
    { name: '舒适类，开灯，房间内有人清醒', urgency: 'comfort', notify: 'passive', scores: [40], decision: 'admit' },
    { name: '舒适类，开灯，房间内有人在办公', urgency: 'comfort', notify: 'passive', activity: '办公', scores: [8], decision: 'admit' },
    { name: '舒适类，开灯，房间内有人在睡眠', urgency: 'comfort', notify: 'passive', activity: '睡眠', scores: [4], decision: 'admit' },
    { name: '舒适类，语音告知，房间内有人在睡眠', urgency: 'comfort', notify: 'voice', activity: '睡眠', scores: [1.33], decision: 'downgrade' },
    { name: '舒适类，语音告知，房间内有人在办公', urgency: 'comfort', notify: 'voice', activity: '办公', scores: [1.6], decision: 'admit' },
    { name: '便利类，语音告知，房间内有人在睡眠', urgency: 'convenience', notify: 'voice', activity: '睡眠', scores: [0.13, 0.13, 0.13], decision: 'ask', reason: 'low_score' },
    { name: '便利类，启动扫地机器人，房间内有人清醒', urgency: 'convenience', notify: 'passive', device: 'robot.living', scores: [0.4, 0.4, 0.4], decision: 'ask', reason: 'low_score' },
  ];
  for (const row of rows) {
    h.gate.reset();
    occupy(h, 'living', row.activity);
    const commands = [{ deviceId: row.device ?? 'lamp1', points: [row.device ? 'run' : 'switch'], set: { [row.device ? 'run' : 'switch']: true } }];
    const sources = row.decision === 'ask' ? (['agent', 'proactive', 'schedule'] as const) : (['agent'] as const);
    for (const [index, source] of sources.entries()) {
      const receipt = await h.gate.request(lampOn({ source, memberId: 'owner', urgency: row.urgency, notify: row.notify, commands }));
      const expectedDecision = row.decision === 'ask' ? (source === 'agent' ? 'confirm_required' : source === 'proactive' ? 'reschedule' : 'reject') : row.decision;
      assert.equal(receipt.decision, expectedDecision, row.name);
      assert.equal(receipt.reason, row.reason, row.name);
      assert.ok(Math.abs((receipt.score ?? 0) - row.scores[index]) < 0.006, `${row.name}（${source}）：得分 ${receipt.score}，表中 ${row.scores[index]}`);
    }
  }
});

test('TC-GATE-05 降级放行：执行指令中的告知方式是降级后的方式', async (t) => {
  const h = setup(t);
  occupy(h, 'living', '睡眠');
  const receipt = await h.gate.request(lampOn({ notify: 'voice' }));
  assert.equal(receipt.decision, 'downgrade');
  assert.equal(receipt.directive?.kind, 'scene');
  assert.equal(receipt.directive?.kind === 'scene' ? receipt.directive.notifyOverride : undefined, 'push');
  // App 提示也可能需要降级：成员（权重 2）发起的舒适类请求，房间里有人在睡眠，push 得 0.67，passive 得 2
  h.gate.reset();
  const push = await h.gate.request(lampOn({ source: 'agent', memberId: 'member', notify: 'push' }));
  assert.equal(push.decision, 'downgrade');
  assert.equal(push.directive?.kind === 'scene' ? push.directive.notifyOverride : undefined, 'passive');
  h.gate.reset();
  const passive = await h.gate.request(lampOn({ notify: 'passive', urgency: 'convenience' }));
  assert.equal(passive.decision, 'reschedule', 'passive 和 none 不能再降');
});

test('TC-GATE-06 Agent 来源得分不足：先要求用户确认，带 confirmed 重新提交后放行', async (t) => {
  const h = setup(t);
  occupy(h, 'living', '睡眠');
  const first = await h.gate.request(lampOn({ source: 'agent', memberId: 'owner', urgency: 'convenience', notify: 'voice' }));
  assert.equal(first.decision, 'confirm_required');
  assert.equal(first.reason, 'low_score');
  assert.equal(h.executed.length, 0);
  const second = await h.gate.request(lampOn({ source: 'agent', memberId: 'owner', urgency: 'convenience', notify: 'voice', confirmed: true }));
  assert.equal(second.decision, 'admit');
  assert.equal(h.executed.length, 1);
});

test('TC-GATE-07 主动服务来源得分不足：返回改期，建议的时间是提交时间加 10 分钟', async (t) => {
  const h = setup(t);
  occupy(h, 'living', '睡眠');
  const now = Date.now();
  const receipt = await h.gate.request(lampOn({ urgency: 'convenience', notify: 'passive' }));
  assert.equal(receipt.decision, 'reschedule');
  assert.equal(receipt.reason, 'low_score');
  assert.equal(receipt.notBefore, now + 10 * 60 * 1000);
});

test('TC-GATE-08 预定时刻来源得分不足：返回拒绝，原因是得分不足', async (t) => {
  const h = setup(t);
  occupy(h, 'living', '睡眠');
  const receipt = await h.gate.request(lampOn({ source: 'schedule', urgency: 'convenience', notify: 'passive' }));
  assert.equal(receipt.decision, 'reject');
  assert.equal(receipt.reason, 'low_score');
});

test('TC-GATE-09 冲突仲裁：争用同一功能点的三种比较；争用不同功能点不算冲突', async (t) => {
  // 已确认的请求不做准入打分，得分是 U × W：便利类 4，舒适类 40，紧急类 400（成员为所有者）
  const higher = setup(t);
  await higher.gate.request(lampOn({ source: 'agent', memberId: 'owner', urgency: 'convenience', confirmed: true }));
  const wins = await higher.gate.request(lampOn({ source: 'agent', memberId: 'owner', urgency: 'safety', confirmed: true }));
  assert.equal(wins.decision, 'admit', '高于对方的两倍：放行');
  assert.equal(higher.gate.holdCount(), 1, '用新请求的占用替换对方的占用');

  const lower = setup(t);
  await lower.gate.request(lampOn({ source: 'agent', memberId: 'owner', urgency: 'safety', confirmed: true }));
  const loses = await lower.gate.request(lampOn({ source: 'agent', memberId: 'owner', urgency: 'convenience', confirmed: true }));
  assert.equal(loses.decision, 'reject');
  assert.equal(loses.reason, 'conflict_lower');

  const tie = setup(t);
  await tie.gate.request(lampOn({ source: 'agent', memberId: 'owner', confirmed: true }));
  const tieUnconfirmed = await tie.gate.request(lampOn({ source: 'agent', memberId: 'owner', urgency: 'comfort' }));
  assert.equal(tieUnconfirmed.decision, 'reject', '相差不到两倍，用户没有确认：拒绝');
  assert.equal(tieUnconfirmed.reason, 'conflict_tie');
  const tieProactive = await tie.gate.request(lampOn({ urgency: 'comfort', notify: 'none', sceneId: 'rule.living.other' }));
  assert.equal(tieProactive.reason, 'conflict_tie', '相差不到两倍，来源是主动服务：拒绝');
  const tieConfirmed = await tie.gate.request(lampOn({ source: 'agent', memberId: 'owner', urgency: 'comfort', confirmed: true }));
  assert.equal(tieConfirmed.decision, 'admit', '相差不到两倍，来源是 Agent 且用户已确认：放行');

  const otherPoint = setup(t);
  await otherPoint.gate.request(lampOn({ source: 'agent', memberId: 'owner', confirmed: true }));
  const brightness = await otherPoint.gate.request(lampOn({ source: 'agent', memberId: 'owner', urgency: 'comfort', commands: [{ deviceId: 'lamp1', points: ['brightness'], set: { brightness: 50 } }], confirmed: true }));
  assert.equal(brightness.decision, 'admit', '争用同一设备的不同功能点不算冲突');
});

test('TC-GATE-10 资源占用：执行回执到达后占用被删除，后续请求不再与它冲突', async (t) => {
  const h = setup(t);
  const first = await h.gate.request(lampOn({ source: 'agent', memberId: 'owner', confirmed: true }));
  assert.equal(first.decision, 'admit');
  assert.equal(h.gate.holdCount(), 1);
  h.gate.onReceipt({ directiveId: 'dir-x', requestId: first.requestId, status: 'succeeded', failures: [], startedAt: 0, finishedAt: 0 });
  assert.equal(h.gate.holdCount(), 0);
  const next = await h.gate.request(lampOn({ source: 'agent', memberId: 'owner', urgency: 'comfort' }));
  assert.equal(next.decision, 'admit');
});

test('TC-GATE-11 检查顺序：安全检查不通过时，不做准入打分，也不检查冲突', async (t) => {
  const h = setup(t);
  await h.gate.request(lampOn({ source: 'agent', memberId: 'owner', urgency: 'safety', confirmed: true }));
  const before = h.reads();
  const receipt = await h.gate.request(lampOn({ commands: [{ deviceId: 'ghost', points: ['switch'] }] }));
  assert.equal(receipt.reason, 'unknown_command');
  assert.equal(h.reads() - before, 0, '安全检查不通过时不读取情境，也就是不做准入打分');
  assert.equal(h.gate.holdCount(), 1, '也不检查冲突');
});

test('TC-GATE-12 成员不存在、读取不到情境、占用到期、进程重启', async (t) => {
  {
    const h = setup(t);
    occupy(h, 'living');
    // 成员不存在时角色权重取 1：便利类 1 × 1 ÷ (1 × 1) = 1，恰好达到阈值
    const receipt = await h.gate.request(lampOn({ source: 'agent', memberId: 'ghost', urgency: 'convenience', notify: 'none' }));
    assert.equal(receipt.decision, 'admit');
    assert.equal(receipt.score, 1);
    const irreversible = await h.gate.request(lampOn({ source: 'agent', memberId: 'ghost', confirmed: true, commands: [{ deviceId: 'door.living', points: ['locked'], set: { locked: false } }], sceneId: undefined }));
    assert.equal(irreversible.reason, 'not_permitted', '涉及不可逆功能点时按没有权限处理');
  }
  {
    // 读取情境的函数没有设置：按房间里没有人处理，不做准入打分；隐私检查按家中没有其他成员处理
    const h = setup(t, { provider: false });
    const camera = lampOn({ commands: [{ deviceId: 'camera.study', points: ['switch'], set: { switch: true } }] });
    const receipt = await h.gate.request(camera);
    assert.equal(receipt.decision, 'admit');
    assert.equal(receipt.score, 40, '没有做准入打分的请求，C 取 1、D 取 1');
    assert.equal(h.reads(), 0);
  }
  {
    // 读取情境时出错：同上，并写错误日志
    const h = setup(t, { broken: true });
    const receipt = await h.gate.request(lampOn({ commands: [{ deviceId: 'camera.study', points: ['switch'], set: { switch: true } }] }));
    assert.equal(receipt.decision, 'admit');
    await h.logger.flush();
    const errors = h.logger.read(0, Date.now(), ['error']);
    assert.equal(errors.length, 1);
    assert.match(String((errors[0].data as { message: string }).message), /读取情境失败/);
  }
  {
    // 放行后一直没有收到回执：占用到期后被删除
    const h = setup(t);
    await h.gate.request(lampOn({ source: 'agent', memberId: 'owner', confirmed: true }));
    assert.equal(h.gate.holdCount(), 1);
    await advance(h.config.conflictHoldMs + 1000, 1000);
    assert.equal(h.gate.holdCount(), 0);
    const next = await h.gate.request(lampOn({ source: 'agent', memberId: 'owner', urgency: 'comfort' }));
    assert.equal(next.decision, 'admit');
  }
  {
    // 进程重启后占用表是空的
    const h = setup(t);
    await h.gate.request(lampOn({ source: 'agent', memberId: 'owner', confirmed: true }));
    h.gate.reset();
    assert.equal(h.gate.holdCount(), 0);
  }
});

test('TC-GATE-13 边界：得分恰好等于阈值；恰好是对方的两倍；恰好是对方的一半', async (t) => {
  const h = setup(t);
  // 得分恰好等于阈值：通过
  occupy(h, 'living');
  const atThreshold = await h.gate.request(lampOn({ source: 'agent', memberId: 'ghost', urgency: 'convenience', notify: 'none' }));
  assert.equal(atThreshold.decision, 'admit');
  assert.equal(atThreshold.score, 1);

  // 恰好是对方的两倍（成员 2 × 舒适类 10 = 20，访客 1 × 舒适类 10 = 10）：属于“相差不到两倍”
  const base = await h.gate.request(lampOn({ source: 'agent', memberId: GUEST_ID, urgency: 'comfort', notify: 'none', confirmed: true }));
  assert.equal(base.decision, 'admit');
  assert.equal(base.score, 10);
  const double = await h.gate.request(lampOn({ source: 'agent', memberId: 'member', urgency: 'comfort', notify: 'none' }));
  assert.equal(double.decision, 'reject', '恰好两倍不放行');
  assert.equal(double.reason, 'conflict_tie');

  // 恰好是对方的一半：也属于“相差不到两倍”，不是 conflict_lower
  const half = setup(t);
  await half.gate.request(lampOn({ source: 'agent', memberId: 'member', urgency: 'comfort', notify: 'none', confirmed: true }));
  const halfReceipt = await half.gate.request(lampOn({ source: 'agent', memberId: GUEST_ID, urgency: 'comfort', notify: 'none' }));
  assert.equal(halfReceipt.decision, 'reject');
  assert.equal(halfReceipt.reason, 'conflict_tie');
  assert.deepEqual(membersAtHome(undefined), []);
});

test('TC-GATE-14 性能：一个请求从提交到返回回执不超过 20 毫秒', async (t) => {
  const h = setup(t);
  occupy(h, 'living', '观影');
  const started = performance.now();
  const receipt = await h.gate.request(lampOn({ notify: 'push' }));
  const elapsed = performance.now() - started;
  assert.equal(receipt.decision, 'admit');
  assert.ok(elapsed <= 20, `耗时 ${elapsed.toFixed(2)} 毫秒`);
});
