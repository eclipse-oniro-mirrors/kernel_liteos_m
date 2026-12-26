// 端侧设备管理模块的单元测试：TC-DEV-01 至 TC-DEV-10。
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import type { PropertyValue } from '../../src/common/types.ts';
import { DEFAULT_CONFIG, type HubConfig } from '../../src/common/config.ts';
import { Logger } from '../../src/common/log.ts';
import type { AdapterContext, DeviceAdapter } from '../../src/device/adapter.ts';
import { DeviceModule } from '../../src/device/device-module.ts';
import { SimulatedAdapter, type SimulatedFile } from '../../src/device/simulated.ts';
import type { DeviceCapability, DeviceEvent, DeviceMeta } from '../../src/device/types.ts';
import { DEFAULTS_DIR, advance, flush, makeTempDir, removeDir, resetTimersAfterEach, sleep, useFakeTime } from '../helpers/harness.ts';

resetTimersAfterEach();

const meta = (deviceId: string, adapter: string, room = 'living'): DeviceMeta => ({ deviceId, name: deviceId, type: 'light', room, adapter, online: false, registeredAt: 0, lastSeenAt: 0 });
const capability = (deviceId: string): DeviceCapability => ({
  deviceId,
  properties: [
    { name: 'switch', type: 'boolean' },
    { name: 'brightness', type: 'number', unit: '%', min: 0, max: 100 },
    { name: 'mode', type: 'string', values: ['low', 'high'] },
  ],
  functionPoints: [
    { name: 'switch', type: 'boolean', reversible: true, intrusion: 'passive', privacy: false },
    { name: 'brightness', type: 'number', min: 0, max: 100, reversible: true, intrusion: 'passive', privacy: false },
    { name: 'mode', type: 'string', values: ['low', 'high'], reversible: true, intrusion: 'passive', privacy: false },
  ],
  events: [{ name: 'pressed', params: [] }],
});

/** 测试用的适配器：登记两台设备和一个设备组，行为由测试指定 */
class TestAdapter implements DeviceAdapter {
  id: string;
  ctx: AdapterContext | undefined;
  sends: { deviceId: string; set: Record<string, PropertyValue> }[] = [];
  /** 设置之后隔多久上报新状态；没有给出时立即上报 */
  reportDelayMs: number | undefined = 0;
  failStart = false;
  register = true;
  deviceIds = ['a', 'b'];

  constructor(id = 'test') {
    this.id = id;
  }

  async start(ctx: AdapterContext): Promise<void> {
    if (this.failStart) throw new Error('适配器启动失败');
    this.ctx = ctx;
    if (this.register) {
      this.deviceIds.forEach((deviceId, index) => ctx.registerDevice(meta(deviceId, this.id, index === 0 ? 'living' : 'study'), capability(deviceId)));
      ctx.registerGroup({ groupId: 'g', name: '组', room: 'living', deviceIds: this.deviceIds });
    }
    for (const deviceId of this.deviceIds) {
      ctx.setOnline(deviceId, true);
      ctx.reportState(deviceId, { switch: false, brightness: 10, mode: 'low' });
    }
  }

  async stop(): Promise<void> {
    this.ctx = undefined;
  }

  async send(deviceId: string, set: Record<string, PropertyValue>): Promise<void> {
    this.sends.push({ deviceId, set });
    const ctx = this.ctx!;
    setTimeout(() => ctx.reportState(deviceId, set), this.reportDelayMs ?? 0);
  }
}

interface Rig {
  device: DeviceModule;
  adapter: TestAdapter;
  events: DeviceEvent[];
  config: HubConfig;
  logger: Logger;
  dir: string;
}

function rig(t: { after(fn: () => unknown): void }, options: { adapters?: DeviceAdapter[]; config?: Partial<HubConfig>; start?: boolean } = {}): Rig {
  useFakeTime();
  const dir = makeTempDir();
  const logger = new Logger(path.join(dir, 'logs'));
  const config = structuredClone(DEFAULT_CONFIG);
  Object.assign(config, options.config);
  const adapter = new TestAdapter();
  const device = new DeviceModule({ dataDir: dir, defaultsDir: DEFAULTS_DIR, config, logger, adapters: options.adapters ?? [adapter] });
  const events: DeviceEvent[] = [];
  device.onEvent((event) => events.push(event));
  t.after(async () => {
    await device.stop();
    await logger.close();
    removeDir(dir);
  });
  void (options.start === false ? 0 : device.start());
  return { device, adapter, events, config, logger, dir };
}

test('TC-DEV-01 登记两台设备和一个设备组，重新启动后仍然在，状态都是离线', async (t) => {
  const first = rig(t);
  await flush();
  assert.deepEqual(first.device.listDevices().map((meta) => meta.deviceId).sort(), ['a', 'b']);
  assert.deepEqual(first.device.listGroups().map((group) => group.groupId), ['g']);
  assert.ok(first.device.listDevices().every((meta) => meta.online));
  await first.device.stop();
  // 重新启动：适配器不再登记，读出的设备全部置为离线
  const again = new TestAdapter();
  again.register = false;
  again.deviceIds = [];
  const device = new DeviceModule({ dataDir: first.dir, defaultsDir: DEFAULTS_DIR, config: first.config, logger: first.logger, adapters: [again] });
  await device.start();
  try {
    assert.deepEqual(device.listDevices().map((meta) => meta.deviceId).sort(), ['a', 'b'], '设备仍然在');
    assert.equal(device.listGroups()[0]?.groupId, 'g', '设备组仍然在');
    assert.ok(device.listDevices().every((meta) => !meta.online), '状态都是离线');
  } finally {
    await device.stop();
  }
});

test('TC-DEV-02 设备上报一个与原来不同的值时发出属性变化事件，旧值正确；相同的值不发事件', async (t) => {
  const r = rig(t);
  await flush();
  r.events.length = 0;
  r.adapter.ctx!.reportState('a', { switch: true });
  assert.equal(r.events.length, 1);
  assert.equal(r.events[0].kind, 'state');
  assert.equal(r.events[0].name, 'switch');
  assert.equal(r.events[0].value, true);
  assert.equal(r.events[0].prev, false, '事件中的旧值正确');
  r.adapter.ctx!.reportState('a', { switch: true });
  assert.equal(r.events.length, 1, '值不变时不发事件');
});

test('TC-DEV-03 执行来源：下发后 1 秒、4 秒的变化来源是 hub，6 秒的变化和其他情况是 external', async (t) => {
  for (const [delay, expected] of [[1000, 'hub'], [4000, 'hub'], [6000, 'external']] as const) {
    const r = rig(t);
    await flush();
    r.events.length = 0;
    r.adapter.reportDelayMs = delay;
    await r.device.control({ deviceId: 'a', set: { switch: true } });
    await advance(delay + 100, 500);
    assert.equal(r.events.length, 1);
    assert.equal(r.events[0].origin, expected, `下发后 ${delay} 毫秒上报的变化来源是 ${expected}`);
  }
  const r = rig(t);
  await flush();
  r.events.length = 0;
  r.adapter.ctx!.reportState('a', { switch: true });
  assert.equal(r.events[0].origin, 'external', '没有任何下发的情况下上报的变化来源是 external');
});

test('TC-DEV-04 设备超过离线时限后没有消息时被置为离线并写日志，再次收到消息后变为在线', async (t) => {
  const r = rig(t, { config: { offlineTimeoutMs: 5000 } });
  await flush();
  await advance(5000);
  r.device.checkOffline();
  assert.equal(r.device.getDevice('a')?.online, true, '恰好到时限时还在线');
  await advance(1);
  r.device.checkOffline();
  assert.equal(r.device.getDevice('a')?.online, false, '超过离线时限后被置为离线');
  assert.equal(r.logger.read(0, Date.now() + 1, ['device_offline']).length, 2, '写一条离线日志');
  r.adapter.ctx!.reportState('a', { switch: true });
  assert.equal(r.device.getDevice('a')?.online, true, '再次收到消息后变为在线');
});

test('TC-DEV-05 设置设备的五种情况，分别返回对应的结果，适配器都没有真正发送指令', async (t) => {
  const r = rig(t);
  await flush();
  r.device.setOnline('b', false);
  const cases: { name: string; command: { deviceId: string; set: Record<string, PropertyValue> }; code: string }[] = [
    { name: '设备不存在', command: { deviceId: 'ghost', set: { switch: true } }, code: 'unknown_device' },
    { name: '设备离线', command: { deviceId: 'b', set: { switch: true } }, code: 'offline' },
    { name: '功能点不存在', command: { deviceId: 'a', set: { color: 'red' } }, code: 'unknown_point' },
    { name: '值超出范围', command: { deviceId: 'a', set: { brightness: 500 } }, code: 'bad_value' },
  ];
  for (const item of cases) {
    const result = await r.device.control(item.command);
    assert.deepEqual(result, { ok: false, code: item.code }, item.name);
  }
  // 适配器发送时出错
  const failing = new TestAdapter();
  const second = rig(t, { adapters: [failing] });
  await flush();
  failing.send = async () => {
    throw new Error('发送失败');
  };
  assert.deepEqual(await second.device.control({ deviceId: 'a', set: { switch: true } }), { ok: false, code: 'adapter_error' }, '适配器发送时出错');
  assert.equal(r.adapter.sends.length + failing.sends.length, 0, '五种情况下适配器都没有真正发送指令');
});

test('TC-DEV-06 设备上报一个已经声明的事件时被发出，没有声明的事件被忽略', async (t) => {
  const r = rig(t);
  await flush();
  r.events.length = 0;
  r.adapter.ctx!.reportEvent('a', 'pressed');
  assert.equal(r.events.length, 1);
  assert.equal(r.events[0].kind, 'event');
  assert.equal(r.events[0].name, 'pressed');
  assert.equal(r.events[0].origin, 'external');
  r.adapter.ctx!.reportEvent('a', 'bogus');
  assert.equal(r.events.length, 1, '没有声明的事件被忽略');
});

test('TC-DEV-07 通过控制工具设置模拟设备，1 秒内能读到设置的值', async () => {
  const dir = makeTempDir();
  const logger = new Logger(path.join(dir, 'logs'));
  const config = structuredClone(DEFAULT_CONFIG);
  const device = new DeviceModule({ dataDir: dir, defaultsDir: DEFAULTS_DIR, config, logger });
  await device.start();
  try {
    assert.deepEqual(await device.control({ deviceId: 'light.study', set: { switch: true, brightness: 60 } }), { ok: true, code: 'sent' });
    await sleep(900);
    const values = device.getState('light.study')?.values;
    assert.equal(values?.switch.value, true);
    assert.equal(values?.brightness.value, 60);
    assert.equal(device.getFrame('study')?.format, 'jpeg', '书房有摄像头，能取到画面');
    assert.equal(device.getFrame('kitchen'), null, '房间里没有摄像头时返回 null');
  } finally {
    await device.stop();
    await logger.close();
    removeDir(dir);
  }
});

test('TC-DEV-08 devices.json 损坏、没有登记的设备的数据、一个适配器启动失败', async (t) => {
  {
    // devices.json 的内容损坏：原文件被备份，按没有设备处理
    const r = rig(t);
    await flush();
    await r.device.stop();
    fs.writeFileSync(path.join(r.dir, 'device', 'devices.json'), '{broken');
    const fresh = new DeviceModule({ dataDir: r.dir, defaultsDir: DEFAULTS_DIR, config: r.config, logger: r.logger, adapters: [] });
    await fresh.start();
    try {
      assert.deepEqual(fresh.listDevices(), []);
      assert.equal(fs.readFileSync(path.join(r.dir, 'device', 'devices.json.bak'), 'utf8'), '{broken', '原文件被备份');
    } finally {
      await fresh.stop();
    }
  }
  {
    // 收到一台没有登记的设备的数据：忽略并写警告日志
    const r = rig(t);
    await flush();
    r.adapter.ctx!.reportState('ghost', { switch: true });
    assert.equal(r.device.getState('ghost'), undefined);
    assert.equal(r.logger.read(0, Date.now() + 1, ['warn']).length, 1);
  }
  {
    // 一个适配器启动失败：只有这个适配器的设备保持离线，其他适配器照常工作
    const dir = makeTempDir();
    const logger = new Logger(path.join(dir, 'logs'));
    const config = structuredClone(DEFAULT_CONFIG);
    // 先让两个适配器都登记设备，再让其中一个启动失败
    const good = new TestAdapter('good');
    const bad = new TestAdapter('bad');
    bad.deviceIds = ['c'];
    const first = new DeviceModule({ dataDir: dir, defaultsDir: DEFAULTS_DIR, config, logger, adapters: [good, bad] });
    await first.start();
    await first.stop();
    bad.failStart = true;
    bad.register = false;
    good.register = false;
    const second = new DeviceModule({ dataDir: dir, defaultsDir: DEFAULTS_DIR, config, logger, adapters: [good, bad] });
    t.after(async () => {
      await second.stop();
      await logger.close();
      removeDir(dir);
    });
    await second.start();
    assert.equal(second.getDevice('a')?.online, true, '正常适配器的设备照常工作');
    assert.equal(second.getDevice('b')?.online, true);
    assert.equal(second.getDevice('c')?.online, false, '启动失败的适配器的设备保持离线');
    assert.deepEqual(second.runningAdapters(), ['good']);
    assert.ok(logger.read(0, Date.now() + 1, ['error']).some((record) => String((record.data as { adapter?: string }).adapter) === 'bad'));
  }
});

test('TC-DEV-09 功能点的值取范围的上下限时通过，超出时被拒绝；字符串取可取值之内和之外的值', async (t) => {
  const r = rig(t);
  await flush();
  assert.equal((await r.device.control({ deviceId: 'a', set: { brightness: 0 } })).code, 'sent');
  assert.equal((await r.device.control({ deviceId: 'a', set: { brightness: 100 } })).code, 'sent', '上下限通过校验');
  assert.equal((await r.device.control({ deviceId: 'a', set: { brightness: 100.01 } })).code, 'bad_value', '刚好超出上限被拒绝');
  assert.equal((await r.device.control({ deviceId: 'a', set: { mode: 'high' } })).code, 'sent');
  assert.equal((await r.device.control({ deviceId: 'a', set: { mode: 'medium' } })).code, 'bad_value', '可取值之外的值被拒绝');
  assert.equal((await r.device.control({ deviceId: 'a', set: { switch: 'on' } })).code, 'bad_value', '类型不一致被拒绝');
});

test('TC-DEV-10 性能：状态上报到事件发出不超过 5 毫秒；100 台设备时的一次离线检查不超过 10 毫秒；控制工具的校验不超过 2 毫秒', async (t) => {
  const dir = makeTempDir();
  const logger = new Logger(path.join(dir, 'logs'));
  const config = structuredClone(DEFAULT_CONFIG);
  const description: SimulatedFile = { devices: [], groups: [] };
  for (let i = 0; i < 100; i += 1) {
    description.devices.push({
      deviceId: `lamp.${i}`,
      name: `灯 ${i}`,
      type: 'light',
      room: 'living',
      properties: [{ name: 'switch', type: 'boolean' }],
      functionPoints: [{ name: 'switch', type: 'boolean', reversible: true, intrusion: 'passive', privacy: false }],
      events: [],
    });
  }
  fs.mkdirSync(path.join(dir, 'device'), { recursive: true });
  fs.writeFileSync(path.join(dir, 'device', 'simulated-devices.json'), JSON.stringify(description));
  const simulated = new SimulatedAdapter({ file: path.join(dir, 'device', 'simulated-devices.json'), defaultsDir: DEFAULTS_DIR, log: logger.scoped('device') });
  const device = new DeviceModule({ dataDir: dir, defaultsDir: DEFAULTS_DIR, config, logger, adapters: [simulated] });
  t.after(async () => {
    await device.stop();
    await logger.close();
    removeDir(dir);
  });
  await device.start();
  assert.equal(device.listDevices().length, 100);
  let emittedAt = 0;
  device.onEvent(() => {
    emittedAt = performance.now();
  });
  const reportedAt = performance.now();
  simulated.setState('lamp.50', { switch: true });
  const eventMs = emittedAt - reportedAt;
  assert.ok(eventMs <= 5, `状态上报到事件发出用了 ${eventMs.toFixed(2)} 毫秒`);
  const checkStart = performance.now();
  device.checkOffline();
  const checkMs = performance.now() - checkStart;
  assert.ok(checkMs <= 10, `100 台设备时的一次离线检查用了 ${checkMs.toFixed(2)} 毫秒`);
  const validateStart = performance.now();
  for (let i = 0; i < 100; i += 1) device.controlTool.validate({ deviceId: `lamp.${i}`, set: { switch: true } }, Date.now());
  const validateMs = (performance.now() - validateStart) / 100;
  assert.ok(validateMs <= 2, `控制工具的校验平均用了 ${validateMs.toFixed(3)} 毫秒`);
});
