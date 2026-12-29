// OneConnect 适配器的单元测试：TC-OC-01 至 TC-OC-13。
// 运行真实的适配器和设备管理模块，只把应用的本机接口换成替身（tests/helpers/oneconnect-app.ts）。不访问网络。
// 适配器接入设备管理模块之后的两个用例在 oneconnect-wiring.test.ts 中。
import test from 'node:test';
import assert from 'node:assert/strict';
import path from 'node:path';
import type { FetchLike } from '../../src/common/types.ts';
import { DEFAULT_CONFIG } from '../../src/common/config.ts';
import { Logger } from '../../src/common/log.ts';
import { DeviceModule } from '../../src/device/device-module.ts';
import type { DeviceCapability } from '../../src/device/types.ts';
import { DEVICE_POLL_MS, EVENT_POLL_MS, OneConnectAdapter } from '../../src/device/oneconnect-adapter.ts';
import { CAMERA_A, CAMERA_B, forwarded, records, rig } from '../helpers/oneconnect-app.ts';
import { DEFAULTS_DIR, advance, flush, makeTempDir, removeDir, resetTimersAfterEach, useFakeTime } from '../helpers/harness.ts';

resetTimersAfterEach();

test('TC-OC-01 应用里的设备登记到设备管理模块，在线状态与应用一致；设备没有属性和功能点，有两个事件', async (t) => {
  const r = rig(t, [CAMERA_A, CAMERA_B]);
  await flush();

  const devices = r.device.listDevices();
  assert.deepEqual(devices.map((meta) => meta.deviceId), ['oneconnect.cam-a', 'oneconnect.cam-b'], '设备标识是 oneconnect.<udid>');
  const first = devices[0];
  assert.equal(first.name, '门口摄像头');
  assert.equal(first.type, 'camera');
  assert.equal(first.room, 'unassigned');
  assert.equal(first.adapter, 'oneconnect');
  assert.equal(first.online, true, '应用里在线的设备在这里也在线');
  assert.equal(r.device.getDevice('oneconnect.cam-b')?.online, false, '应用里离线的设备在这里也离线');

  const capability: DeviceCapability | undefined = r.device.getCapability('oneconnect.cam-a');
  assert.deepEqual(capability?.properties, [], '没有可读取的属性');
  assert.deepEqual(capability?.functionPoints, [], '没有可以设置的功能点');
  assert.deepEqual(capability?.events, [
    { name: 'personPassed', params: [{ name: 'eventId', type: 'string', required: true }, { name: 'timestamp', type: 'number', required: true }] },
    { name: 'wakeReported', params: [
      { name: 'wakeId', type: 'string', required: true },
      { name: 'score', type: 'number', required: true },
      { name: 'loudness', type: 'number', required: true },
      { name: 'timestamp', type: 'number', required: true },
    ] },
  ]);

  assert.equal((await records(r.logger, 'device_registered')).length, 2, '登记时各写一条日志');
  assert.equal((await records(r.logger, 'device_offline')).length, 0, '登记时没有设备从在线变成离线');
  const online = await records(r.logger, 'device_online');
  assert.deepEqual(online.map((record) => (record.data as { deviceId: string }).deviceId), ['oneconnect.cam-a'], '只有在线的那台写了上线日志');
});

test('TC-OC-02 设备在应用里上线、离线后这里跟着变化；一直在线的设备过了离线时限仍然在线', async (t) => {
  const r = rig(t, [CAMERA_A, CAMERA_B]);
  await flush();
  assert.equal(r.device.getDevice('oneconnect.cam-b')?.online, false);

  r.app.devices[1].online = true;
  r.app.devices[0].online = false;
  await advance(DEVICE_POLL_MS);
  assert.equal(r.device.getDevice('oneconnect.cam-b')?.online, true, '应用里上线后，下一次取设备列表时上线');
  assert.equal(r.device.getDevice('oneconnect.cam-a')?.online, false, '应用里离线后，下一次取设备列表时离线');
  const offline = await records(r.logger, 'device_offline');
  assert.equal(offline.length, 1);
  assert.equal((offline[0].data as { deviceId: string }).deviceId, 'oneconnect.cam-a', '离线时写一条离线日志');

  // 设备管理模块把超过 offlineTimeoutMs（60 秒）没有消息的设备判为离线；适配器每 20 秒为在线的设备上报一次
  await advance(5 * 60 * 1000);
  assert.equal(r.device.getDevice('oneconnect.cam-b')?.online, true, '5 分钟后仍然在线');
  assert.equal(r.device.getDevice('oneconnect.cam-a')?.online, false);
  assert.equal((await records(r.logger, 'device_offline')).length, 1, '在线的设备没有被判为离线');
  assert.equal(forwarded(r).length, 0, '状态的上报不产生设备事件');
});

test('TC-OC-03 设备上报的有人经过和唤醒上报换成这里的设备标识后转交，参数原样保留；每一条只转交一次', async (t) => {
  const r = rig(t, [CAMERA_A]);
  await flush();
  r.app.reports = [
    { seq: 1, type: 'personPassed', udid: 'cam-a', eventId: 'evt-1', timestamp: 1790000000000 },
    { seq: 2, type: 'wakeReported', udid: 'cam-a', wakeId: 'wake-1', score: 90.5, loudness: 40, timestamp: 1790000001000 },
  ];

  await advance(EVENT_POLL_MS);
  assert.deepEqual(forwarded(r), [
    ['oneconnect.cam-a', 'personPassed', { eventId: 'evt-1', timestamp: 1790000000000 }],
    ['oneconnect.cam-a', 'wakeReported', { wakeId: 'wake-1', score: 90.5, loudness: 40, timestamp: 1790000001000 }],
  ]);
  assert.ok(r.events.every((event) => event.kind === 'event' && event.origin === 'external'));

  // 之后再取事件：已经取走的不会再转交
  await advance(EVENT_POLL_MS * 3);
  assert.equal(forwarded(r).length, 2);
  const last = r.app.queries.filter((query) => query.startsWith('/oneconnect/events')).at(-1);
  assert.equal(last, '/oneconnect/events?since=2', '下一次从已经取到的序号之后取');

  // 日志里有转交的记录
  const logged = (await records(r.logger, 'info')).filter((record) => (record.data as { name?: string }).name === 'wakeReported');
  assert.equal(logged.length, 1);
  assert.equal((logged[0].data as { deviceId: string }).deviceId, 'oneconnect.cam-a');
});

test('TC-OC-04 应用里的事件还有这三种情况：不认识的类型、缺少参数、来自还没有登记的设备', async (t) => {
  const r = rig(t, [CAMERA_A]);
  await flush();
  r.app.reports = [
    { seq: 1, type: 'somethingNew', udid: 'cam-a', eventId: 'x' },
    { seq: 2, type: 'personPassed', udid: 'cam-a', eventId: 'evt-2' },
    { seq: 3, type: 'personPassed', udid: 'cam-new', eventId: 'evt-3', timestamp: 3 },
  ];

  await advance(EVENT_POLL_MS);
  assert.deepEqual(forwarded(r), [], '三种情况都不转交');
  assert.equal((await records(r.logger, 'warn')).length, 1, '缺少参数时写一条警告日志');
  assert.equal(((await records(r.logger, 'warn'))[0].data as { param: string }).param, 'timestamp');
  // 来自还没有登记的设备：适配器随即刷新设备列表。这台设备不在应用里，所以不登记，这一条上报也不转交
  assert.equal(r.device.getDevice('oneconnect.cam-new'), undefined);
  assert.equal(r.app.queries.filter((query) => query === '/oneconnect/devices').length, 2, '启动时取过一次，这时又取了一次');
  assert.ok((await records(r.logger, 'info')).some((record) => String((record.data as { message?: string }).message).includes('设备不在应用里')), '写一条日志说明这条上报没有转交');

  // 这台设备之后出现在应用里：下一次取设备列表时登记，它后面的事件就能转交
  r.app.devices.push({ udid: 'cam-new', name: '新摄像头', type: '摄像头', online: true });
  await advance(DEVICE_POLL_MS);
  assert.equal(r.device.getDevice('oneconnect.cam-new')?.online, true);
  r.app.reports.push({ seq: 4, type: 'personPassed', udid: 'cam-new', eventId: 'evt-4', timestamp: 4 });
  await advance(EVENT_POLL_MS);
  assert.deepEqual(forwarded(r), [['oneconnect.cam-new', 'personPassed', { eventId: 'evt-4', timestamp: 4 }]]);
});

test('TC-OC-05 设备在应用里被移除后，它从设备管理里消失；之后应用里又有了它，会重新登记', async (t) => {
  const r = rig(t, [CAMERA_A, CAMERA_B]);
  await flush();
  assert.equal(r.device.listDevices().length, 2);

  r.app.devices = [CAMERA_A];
  await advance(DEVICE_POLL_MS);
  assert.deepEqual(r.device.listDevices().map((meta) => meta.deviceId), ['oneconnect.cam-a'], '被移除的设备已经注销');

  // 已被移除的设备的事件不转交，也不去刷新设备列表
  r.app.reports = [{ seq: 1, type: 'personPassed', udid: 'cam-b', eventId: 'evt-1', timestamp: 1 }];
  await advance(EVENT_POLL_MS);
  assert.deepEqual(forwarded(r), []);

  r.app.devices = [CAMERA_A, { ...CAMERA_B, online: true }];
  await advance(DEVICE_POLL_MS);
  const again = r.device.getDevice('oneconnect.cam-b');
  assert.equal(again?.online, true, '重新登记后在线状态与应用一致');
  assert.equal((await records(r.logger, 'device_registered')).length, 3, '重新登记时再写一条登记日志');
});

test('TC-OC-06 应用没有应答：启动不受影响，记一条日志，之后每一轮不再重复记；应用恢复后设备出现', async (t) => {
  const r = rig(t, [CAMERA_A], (app) => {
    app.down = true;
  });
  await flush();
  assert.deepEqual(r.device.listDevices(), [], '应用没有应答时没有设备');
  assert.equal((await records(r.logger, 'warn')).length, 1, '只在第一次失败时写一条警告');
  assert.match(String(((await records(r.logger, 'warn'))[0].data as { reason?: string }).reason), /network/);

  // 连续失败不再重复记日志
  await advance(EVENT_POLL_MS * 3 + DEVICE_POLL_MS);
  assert.equal((await records(r.logger, 'warn')).length, 1);
  assert.equal(r.device.runningAdapters().length, 1, '适配器仍在运行');

  r.app.down = false;
  await advance(DEVICE_POLL_MS);
  assert.deepEqual(r.device.listDevices().map((meta) => meta.deviceId), ['oneconnect.cam-a'], '应用恢复应答后，下一次取设备列表时设备出现');
  assert.equal(r.device.getDevice('oneconnect.cam-a')?.online, true);
  assert.ok((await records(r.logger, 'info')).some((record) => String((record.data as { message?: string }).message).includes('恢复')), '恢复应答时写一条日志');
});

test('TC-OC-07 应用应答的状态码不是 2xx（应用的版本里没有这两个查询）：与没有应答同样处理', async (t) => {
  const r = rig(t, [CAMERA_A], (app) => {
    app.status = 404;
  });
  await flush();
  assert.deepEqual(r.device.listDevices(), []);
  assert.equal((await records(r.logger, 'warn')).length, 1);
  assert.equal(((await records(r.logger, 'warn'))[0].data as { status?: number }).status, 404);

  r.app.status = 0;
  await advance(DEVICE_POLL_MS);
  assert.deepEqual(r.device.listDevices().map((meta) => meta.deviceId), ['oneconnect.cam-a']);
});

test('TC-OC-08 启动时不转交应用里已有的设备上报，之后的上报照常转交；应用重启后序号从头开始，新的上报不丢', async (t) => {
  const r = rig(t, [CAMERA_A], (app) => {
    app.reports = [1, 2, 3].map((seq) => ({ seq, type: 'personPassed', udid: 'cam-a', eventId: `old-${seq}`, timestamp: seq }));
  });
  await flush();
  assert.deepEqual(forwarded(r), [], '启动前应用里已有的上报不转交');
  assert.equal(r.app.queries.filter((query) => query.startsWith('/oneconnect/events')).at(-1), '/oneconnect/events?since=0');

  r.app.reports.push({ seq: 4, type: 'personPassed', udid: 'cam-a', eventId: 'new-4', timestamp: 4 });
  await advance(EVENT_POLL_MS);
  assert.deepEqual(forwarded(r).map(([deviceId, name, params]) => params.eventId), ['new-4']);

  // 应用重启：编号从 1 重新开始，批次号变了。重启后的上报已经有 5 条，比原来的序号 4 还多
  r.app.epoch += 1;
  r.app.reports = [1, 2, 3, 4, 5].map((seq) => ({ seq, type: 'personPassed', udid: 'cam-a', eventId: `after-restart-${seq}`, timestamp: 10 + seq }));
  await advance(EVENT_POLL_MS);
  assert.deepEqual(forwarded(r).map(([, , params]) => params.eventId ?? params.wakeId), ['new-4', 'after-restart-1', 'after-restart-2', 'after-restart-3', 'after-restart-4', 'after-restart-5'], '重启之后的上报都转交了，没有因为序号变大而漏掉');
  assert.equal((await records(r.logger, 'warn')).length, 0, '应用重启不算错误');

  // 两条上报之间的序号不连续：应用在取走之前丢掉了一部分，写一条警告，其余的照常转交
  r.app.reports.push({ seq: 9, type: 'personPassed', udid: 'cam-a', eventId: 'gap-9', timestamp: 19 });
  await advance(EVENT_POLL_MS);
  assert.deepEqual(forwarded(r).map(([, , params]) => params.eventId ?? params.wakeId), ['new-4', 'after-restart-1', 'after-restart-2', 'after-restart-3', 'after-restart-4', 'after-restart-5', 'gap-9']);
  assert.equal((await records(r.logger, 'warn')).length, 1);
});

test('TC-OC-09 设备管理没有启动时（应用的应答里 running 为 false）不登记设备，也不改动已经登记的设备', async (t) => {
  // 启动时设备管理还没有启动：没有设备，也不算错误
  const r = rig(t, [CAMERA_A], (app) => {
    app.running = false;
  });
  await flush();
  assert.deepEqual(r.device.listDevices(), []);
  assert.equal((await records(r.logger, 'warn')).length, 0);

  // 设备管理晚一些启动：设备出现
  r.app.running = true;
  await advance(DEVICE_POLL_MS);
  assert.deepEqual(r.device.listDevices().map((meta) => meta.deviceId), ['oneconnect.cam-a']);

  // 设备管理停了：已登记的设备保留，不会因为列表变成空的而被注销
  r.app.running = false;
  await advance(DEVICE_POLL_MS);
  assert.deepEqual(r.device.listDevices().map((meta) => meta.deviceId), ['oneconnect.cam-a']);

  r.app.running = true;
  await advance(DEVICE_POLL_MS);
  assert.equal(r.device.getDevice('oneconnect.cam-a')?.online, true);
});

test('TC-OC-10 适配器停止后不再向应用查询；再次启动时重新取设备', async (t) => {
  const r = rig(t, [CAMERA_A]);
  await flush();
  assert.equal(r.device.listDevices().length, 1);

  await r.device.stop();
  const before = r.app.queries.length;
  await advance(EVENT_POLL_MS * 2 + DEVICE_POLL_MS);
  assert.equal(r.app.queries.length, before, '停止之后没有再查询');

  r.app.devices.push(CAMERA_B);
  await r.device.start();
  await flush();
  assert.deepEqual(r.device.listDevices().map((meta) => meta.deviceId), ['oneconnect.cam-a', 'oneconnect.cam-b'], '再次启动后按应用里的设备更新');
});

test('TC-OC-11 设备还没有登记时收到的上报先记下，设备登记之后转交；设备列表正在刷新时也不遗漏', async (t) => {
  const r = rig(t, [CAMERA_A]);
  await flush();
  // 设备刚配对：应用里有了它，但适配器要等到下一次取设备列表（20 秒后）才会登记。这时它上报了两次
  r.app.devices.push({ udid: 'cam-new', name: '新摄像头', type: '摄像头', online: true });
  r.app.reports = [
    { seq: 1, type: 'personPassed', udid: 'cam-new', eventId: 'held-1', timestamp: 1 },
    { seq: 2, type: 'personPassed', udid: 'cam-a', eventId: 'now-2', timestamp: 2 },
    { seq: 3, type: 'personPassed', udid: 'cam-new', eventId: 'held-3', timestamp: 3 },
  ];

  await advance(EVENT_POLL_MS);
  assert.deepEqual(forwarded(r).map(([deviceId, , params]) => [deviceId, params.eventId]), [
    ['oneconnect.cam-a', 'now-2'],
    ['oneconnect.cam-new', 'held-1'],
    ['oneconnect.cam-new', 'held-3'],
  ], '已登记的设备照常转交；新设备的两条在它登记之后按先后转交');
  assert.equal(r.device.getDevice('oneconnect.cam-new')?.online, true, '适配器随即刷新了设备列表');
  assert.equal(r.app.queries.filter((query) => query === '/oneconnect/devices').length, 2, '没有等到 20 秒后的那一次');
});

test('TC-OC-12 设备管理没有启动期间，设备还没有登记时收到的上报一直等着，设备登记之后才转交', async (t) => {
  const r = rig(t, [CAMERA_A, CAMERA_B], (app) => {
    app.running = false;
  });
  await flush();
  r.app.reports = [{ seq: 1, type: 'personPassed', udid: 'cam-b', eventId: 'held-1', timestamp: 1 }];

  // 设备管理没有启动：没有设备登记，这一条上报等着
  await advance(EVENT_POLL_MS);
  assert.deepEqual(forwarded(r), []);
  assert.equal(r.device.listDevices().length, 0);

  // 设备管理启动：到下一次取设备列表时设备登记，等的上报随之转交
  r.app.running = true;
  await advance(DEVICE_POLL_MS);
  assert.deepEqual(r.device.listDevices().map((meta) => meta.deviceId), ['oneconnect.cam-a', 'oneconnect.cam-b']);
  assert.deepEqual(forwarded(r), [['oneconnect.cam-b', 'personPassed', { eventId: 'held-1', timestamp: 1 }]]);
});

test('TC-OC-13 适配器停止时中止还没有返回的查询；之后查询返回了，也不再登记设备', async (t) => {
  useFakeTime();
  const dir = makeTempDir();
  const logger = new Logger(path.join(dir, 'logs'));
  t.after(async () => {
    await logger.close();
    removeDir(dir);
  });
  // 应用的接口收到查询后先不应答，等到被中止
  const asked: string[] = [];
  let aborted = 0;
  const slowApp: FetchLike = async (input, init) => {
    asked.push(input instanceof URL ? input.href : input);
    return new Promise((_resolve, reject) => {
      init?.signal?.addEventListener('abort', () => {
        aborted += 1;
        reject(new Error('aborted'));
      }, { once: true });
    });
  };
  const adapter = new OneConnectAdapter({ url: 'http://127.0.0.1:8766', log: logger.scoped('device'), fetchImpl: slowApp });
  const device = new DeviceModule({ dataDir: dir, defaultsDir: DEFAULTS_DIR, config: structuredClone(DEFAULT_CONFIG), logger, adapters: [adapter] });
  await device.start();
  await flush();
  assert.equal(asked.length, 2, '启动后发出了两个查询，都还没有返回');

  await device.stop();
  await flush();
  assert.equal(aborted, 2, '两个查询都被中止');
  assert.deepEqual(device.listDevices(), [], '停止之后不再登记设备');
  assert.equal((await records(logger, 'warn')).length, 0, '被中止的查询不记成失败');
});
