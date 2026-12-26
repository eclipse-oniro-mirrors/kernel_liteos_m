// 测试模拟器接口（/sim）的单元测试。
import test from 'node:test';
import assert from 'node:assert/strict';
import { createHub } from '../../src/main.ts';
import { VERSION } from '../../src/version.ts';
import { ROOT, makeTempDir, removeDir } from '../helpers/harness.ts';
import { nodeFetch } from '../helpers/node-fetch.ts';

interface Reply {
  status: number;
  body: Record<string, any>;
}

async function call(url: string, body?: unknown): Promise<Reply> {
  const response = await fetch(
    url,
    body === undefined
      ? undefined
      : { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(body) },
  );
  return { status: response.status, body: (await response.json()) as Record<string, any> };
}

async function withHub(run: (base: string) => Promise<void>): Promise<void> {
  const dir = makeTempDir();
  const hub = await createHub({ dataDir: dir, port: 0, resourceDir: ROOT, fetchImpl: nodeFetch });
  try {
    await run(hub.url);
  } finally {
    await hub.stop();
    removeDir(dir);
  }
}

function findDevice(snapshot: Record<string, any>, deviceId: string): Record<string, any> {
  return (snapshot.devices as Record<string, any>[]).find((device) => device.deviceId === deviceId)!;
}

function findSignal(snapshot: Record<string, any>, key: string): Record<string, any> | undefined {
  return (snapshot.signals as Record<string, any>[]).find((signal) => signal.key === key);
}

test('SIM-01 状态快照包含设备、能力、状态、房间、信号和规则信号', async () => {
  await withHub(async (base) => {
    const { status, body } = await call(`${base}/sim/state`);
    assert.equal(status, 200);
    assert.equal(body.ok, true);
    assert.equal(body.hub.version, VERSION);
    assert.equal(body.devices.length, 15);
    assert.deepEqual(body.rooms, ['hallway', 'study', 'living', 'kitchen']);
    assert.equal(body.groups.length, 1);
    assert.equal(body.groups[0].groupId, 'group.kitchen_lights');
    const door = findDevice(body, 'door.hallway');
    assert.equal(door.name, '门磁');
    assert.equal(door.online, true);
    assert.equal(door.state.open.value, false);
    assert.ok(door.capability.properties.some((property: Record<string, any>) => property.name === 'open'));
    const radar = findDevice(body, 'radar.study');
    assert.equal(radar.state.presence.value, false);
    assert.equal(findSignal(body, 'home.mode')?.value !== undefined, true);
    assert.equal(findSignal(body, 'home.vulnerable')?.value, false);
    assert.deepEqual(body.events, [], '启动时的初始状态不算事件');
    assert.deepEqual(body.rules, []);
  });
});

test('SIM-02 模拟设备状态变化：修改属性，写入设备信号和房间信号，并记入事件', async () => {
  await withHub(async (base) => {
    const changed = await call(`${base}/sim/device/state`, { deviceId: 'door.hallway', values: { open: true } });
    assert.equal(changed.status, 200);
    assert.equal(changed.body.ok, true);

    const lit = await call(`${base}/sim/device/state`, { deviceId: 'light.study', values: { switch: true, brightness: 80 } });
    assert.equal(lit.body.ok, true);

    const presence = await call(`${base}/sim/device/state`, { deviceId: 'radar.study', values: { presence: true } });
    assert.equal(presence.body.ok, true);

    const lux = await call(`${base}/sim/device/state`, { deviceId: 'lux.study', values: { illuminance: 85 } });
    assert.equal(lux.body.ok, true);

    const snapshot = (await call(`${base}/sim/state`)).body;
    assert.equal(findDevice(snapshot, 'door.hallway').state.open.value, true);
    assert.equal(findDevice(snapshot, 'light.study').state.switch.value, true);
    assert.equal(findDevice(snapshot, 'light.study').state.brightness.value, 80);
    assert.equal(findSignal(snapshot, 'device.door.hallway.open')?.value, true);
    assert.equal(findSignal(snapshot, 'device.door.hallway.open')?.source, 'device');
    assert.equal(findSignal(snapshot, 'room.study.presence')?.value, '有人');
    assert.equal(findSignal(snapshot, 'room.study.illuminance')?.value, 85);
    assert.equal(findSignal(snapshot, 'device.light.study.switch')?.value, true);

    const events = snapshot.events as Record<string, any>[];
    const doorEvent = events.find((event) => event.deviceId === 'door.hallway' && event.name === 'open');
    assert.equal(doorEvent?.kind, 'state');
    assert.equal(doorEvent?.prev, false);
    assert.equal(doorEvent?.value, true);
    assert.equal(doorEvent?.origin, 'external');
  });
});

test('SIM-03 模拟设备事件：事件写入情境表，记入事件，并校验事件名和参数', async () => {
  await withHub(async (base) => {
    const sent = await call(`${base}/sim/device/event`, { deviceId: 'smoke.kitchen', name: 'smokeAlarm' });
    assert.equal(sent.status, 200);
    assert.equal(sent.body.ok, true);
    const snapshot = (await call(`${base}/sim/state`)).body;
    const signal = findSignal(snapshot, 'device.smoke.kitchen.smokeAlarm');
    assert.equal(signal?.value, true);
    assert.equal(signal?.source, 'device');
    assert.ok(signal?.ttl > 0 && signal?.ttl <= 60000);
    const event = (snapshot.events as Record<string, any>[]).find((item) => item.kind === 'event' && item.name === 'smokeAlarm');
    assert.equal(event?.origin, 'external');

    const unknown = await call(`${base}/sim/device/event`, { deviceId: 'smoke.kitchen', name: 'fallDetected' });
    assert.equal(unknown.status, 400);
    assert.equal(unknown.body.code, 'unknown_event');

    const extra = await call(`${base}/sim/device/event`, { deviceId: 'smoke.kitchen', name: 'smokeAlarm', params: { room: 'kitchen' } });
    assert.equal(extra.status, 400);
    assert.equal(extra.body.code, 'bad_params');

    const missingDevice = await call(`${base}/sim/device/event`, { deviceId: 'no.such', name: 'smokeAlarm' });
    assert.equal(missingDevice.status, 404);
    assert.equal(missingDevice.body.code, 'unknown_device');
  });
});

test('SIM-04 模拟设备状态时校验设备、属性和取值', async () => {
  await withHub(async (base) => {
    const noDevice = await call(`${base}/sim/device/state`, { deviceId: 'no.such', values: { x: true } });
    assert.equal(noDevice.status, 404);
    assert.equal(noDevice.body.code, 'unknown_device');

    const noProperty = await call(`${base}/sim/device/state`, { deviceId: 'light.study', values: { color: 'red' } });
    assert.equal(noProperty.status, 400);
    assert.equal(noProperty.body.code, 'unknown_property');

    const badType = await call(`${base}/sim/device/state`, { deviceId: 'light.study', values: { switch: 'on' } });
    assert.equal(badType.status, 400);
    assert.equal(badType.body.code, 'bad_value');

    const outOfRange = await call(`${base}/sim/device/state`, { deviceId: 'light.study', values: { brightness: 101 } });
    assert.equal(outOfRange.status, 400);
    assert.equal(outOfRange.body.code, 'bad_value');

    const empty = await call(`${base}/sim/device/state`, { deviceId: 'light.study', values: {} });
    assert.equal(empty.status, 400);
    assert.equal(empty.body.code, 'bad_request');

    const badJson = await fetch(`${base}/sim/device/state`, { method: 'POST', headers: { 'content-type': 'application/json' }, body: '{' });
    assert.equal(badJson.status, 400);
    assert.equal(((await badJson.json()) as Record<string, any>).code, 'bad_json');
  });
});

test('SIM-05 模拟设备离线和重新在线', async () => {
  await withHub(async (base) => {
    const offline = await call(`${base}/sim/device/online`, { deviceId: 'light.hallway', online: false });
    assert.equal(offline.body.ok, true);
    assert.equal(offline.body.online, false);
    let snapshot = (await call(`${base}/sim/state`)).body;
    assert.equal(findDevice(snapshot, 'light.hallway').online, false);

    // 离线设备上报状态后重新在线
    const state = await call(`${base}/sim/device/state`, { deviceId: 'light.hallway', values: { switch: true } });
    assert.equal(state.body.ok, true);
    snapshot = (await call(`${base}/sim/state`)).body;
    assert.equal(findDevice(snapshot, 'light.hallway').online, true);

    const back = await call(`${base}/sim/device/online`, { deviceId: 'light.hallway', online: true });
    assert.equal(back.body.online, true);

    const bad = await call(`${base}/sim/device/online`, { deviceId: 'light.hallway', online: 'yes' });
    assert.equal(bad.status, 400);
    assert.equal(bad.body.code, 'bad_request');
  });
});

test('SIM-06 直接写入和删除情境表信号', async () => {
  await withHub(async (base) => {
    const written = await call(`${base}/sim/signal`, { key: 'room.study.activity', value: '读书', ttlMs: 600000 });
    assert.equal(written.status, 200);
    assert.equal(written.body.ok, true);
    assert.equal(written.body.changed, true);
    assert.equal(written.body.prev, undefined);

    const same = await call(`${base}/sim/signal`, { key: 'room.study.activity', value: '读书', ttlMs: 600000 });
    assert.equal(same.body.changed, false);
    assert.equal(same.body.prev, '读书');

    let snapshot = (await call(`${base}/sim/state`)).body;
    const signal = findSignal(snapshot, 'room.study.activity');
    assert.equal(signal?.value, '读书');
    assert.equal(signal?.source, 'simulator');
    assert.equal(signal?.ttl, 600000);

    const deleted = await call(`${base}/sim/signal/delete`, { key: 'room.study.activity' });
    assert.equal(deleted.body.ok, true);
    assert.equal(deleted.body.existed, true);
    snapshot = (await call(`${base}/sim/state`)).body;
    assert.equal(findSignal(snapshot, 'room.study.activity'), undefined);

    const again = await call(`${base}/sim/signal/delete`, { key: 'room.study.activity' });
    assert.equal(again.body.existed, false);

    const badKey = await call(`${base}/sim/signal`, { key: 'has space', value: true });
    assert.equal(badKey.status, 400);
    assert.equal(badKey.body.code, 'bad_key');
    const badValue = await call(`${base}/sim/signal`, { key: 'x.y', value: { a: 1 } });
    assert.equal(badValue.status, 400);
    assert.equal(badValue.body.code, 'bad_value');
    const badTtl = await call(`${base}/sim/signal`, { key: 'x.y', value: true, ttlMs: 0 });
    assert.equal(badTtl.status, 400);
    assert.equal(badTtl.body.code, 'bad_ttl');
  });
});

test('SIM-07 未知的 /sim 接口返回 404', async () => {
  await withHub(async (base) => {
    const reply = await call(`${base}/sim/unknown`);
    assert.equal(reply.status, 404);
    assert.equal(reply.body.code, 'not_found');
  });
});
