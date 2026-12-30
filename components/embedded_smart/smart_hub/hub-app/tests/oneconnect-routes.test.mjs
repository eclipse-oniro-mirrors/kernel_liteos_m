// 应用本机接口中查询 OneConnect 设备的两个只读查询（oneconnect/OneConnectRoutes.ets）。
// 在电脑上运行真实的 OneConnectRoutes.ets 和 DeviceService.ets，只把原生桥换成替身：不扫描局域网，也不访问网络。
// 运行方法见 tests/load-ets.mjs 的开头。
//
// 用例：
//   R-01  设备管理运行中：列出已接入的设备和各自的在线状态
//   R-02  设备管理没有启动：running 为 false，设备列表是空的，也没有设备上报
//   R-03  按序号取设备上报：只返回序号更大的；只与界面有关的事件不在其中
//   R-04  只保留最近 200 条设备上报
//   R-05  since 写得不对时返回 400；其余的路径和方法返回 404
//   R-06  编号的批次：同一个服务里不变，服务重新创建后改变
import test from 'node:test';
import assert from 'node:assert/strict';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { AGENT_DIR, aliases } from './load-ets.mjs';
import { bridge, pushEvent, resetBridge } from './stubs/oneconnect-native.mjs';

const ONECONNECT_DIR = path.resolve(AGENT_DIR, '../oneconnect').replace(/\\/g, '/');
aliases.set(ONECONNECT_DIR + '/OneConnectNative.ets', new URL('./stubs/oneconnect-native.mjs', import.meta.url).href);

const { DeviceService } = await import(pathToFileURL(ONECONNECT_DIR + '/DeviceService.ets').href);
const { handleOneConnectRequest } = await import(pathToFileURL(ONECONNECT_DIR + '/OneConnectRoutes.ets').href);

const KV_DIR = '/data/storage/el2/base/files/oneconnect';
/** 这次测试开始的时刻：设备上报编号的批次不早于它 */
const STARTED_AT = Date.now();

/** 快照里的一台已接入设备 */
function paired(udid, state) {
  return { udid, prodId: '00414', typeLabel: '摄像头', displayName: `摄像头 ${udid}`, deviceSn: `SN-${udid}`, baseUrl: 'http://192.168.137.20:80', state };
}

function devices(service) {
  return JSON.parse(handleOneConnectRequest(service, 'GET', '/oneconnect/devices', '').body);
}

/** 取序号大于 since 的设备上报。应答里的 epoch（编号的批次）随每次运行不同，比较前把它取出来 */
function events(service, since) {
  const reply = handleOneConnectRequest(service, 'GET', '/oneconnect/events', `since=${since}`);
  assert.equal(reply.status, 200);
  const { epoch, ...rest } = JSON.parse(reply.body);
  assert.ok(Number.isInteger(epoch) && epoch > 0, 'epoch 是创建设备管理服务时的时刻');
  assert.ok(epoch >= STARTED_AT, 'epoch 不早于这次测试开始的时间');
  return rest;
}

test.beforeEach(() => {
  resetBridge();
});

test('R-01 设备管理运行中：列出已接入的设备和各自的在线状态', () => {
  const service = new DeviceService();
  service.open(KV_DIR);
  bridge().snapshot = { paired: [paired('device-1', 'online'), paired('device-2', 'offline'), paired('device-3', 'connecting')], discovered: [] };

  const reply = handleOneConnectRequest(service, 'GET', '/oneconnect/devices', '');

  assert.equal(reply.status, 200);
  // 只有标识、名称、类型和在线状态；连接中不算在线。设备的地址和序列号不给出去
  assert.deepEqual(JSON.parse(reply.body), {
    ok: true,
    running: true,
    devices: [
      { udid: 'device-1', name: '摄像头 device-1', type: '摄像头', online: true },
      { udid: 'device-2', name: '摄像头 device-2', type: '摄像头', online: false },
      { udid: 'device-3', name: '摄像头 device-3', type: '摄像头', online: false }
    ]
  });
});

test('R-02 设备管理没有启动：running 为 false，设备列表是空的，也没有设备上报', () => {
  const service = new DeviceService();

  assert.deepEqual(devices(service), { ok: true, running: false, devices: [] });
  assert.deepEqual(events(service, 0), { ok: true, seq: 0, events: [] });
});

test('R-03 按序号取设备上报：只返回序号更大的；只与界面有关的事件不在其中', () => {
  const service = new DeviceService();
  service.open(KV_DIR);
  pushEvent({ type: 'personPassed', udid: 'device-1', eventId: 'evt-7', timestamp: 1790000000000 });
  pushEvent({ type: 'scanFinished', count: 2 });
  pushEvent({ type: 'wakeReported', udid: 'device-2', wakeId: 'wake-3', score: 90, loudness: 40, timestamp: 1790000001000 });
  pushEvent({ type: 'changed' });

  // 两条设备上报按收到的先后编号，界面用的事件没有被记下
  assert.deepEqual(events(service, 0), {
    ok: true,
    seq: 2,
    events: [
      { seq: 1, type: 'personPassed', udid: 'device-1', eventId: 'evt-7', wakeId: '', score: 0, loudness: 0, timestamp: 1790000000000 },
      { seq: 2, type: 'wakeReported', udid: 'device-2', eventId: '', wakeId: 'wake-3', score: 90, loudness: 40, timestamp: 1790000001000 }
    ]
  });
  // 从序号 1 之后取：只有第二条。seq 仍然是最大的序号
  assert.deepEqual(events(service, 1), { ok: true, seq: 2, events: [
    { seq: 2, type: 'wakeReported', udid: 'device-2', eventId: '', wakeId: 'wake-3', score: 90, loudness: 40, timestamp: 1790000001000 }
  ] });
  // 已经取到最新：没有新的上报
  assert.deepEqual(events(service, 2), { ok: true, seq: 2, events: [] });
  // 序号比现有的还大：同样没有
  assert.deepEqual(events(service, 99), { ok: true, seq: 2, events: [] });
});

test('R-04 只保留最近 200 条设备上报', () => {
  const service = new DeviceService();
  service.open(KV_DIR);
  for (let i = 1; i <= 205; i += 1) {
    pushEvent({ type: 'personPassed', udid: 'device-1', eventId: `evt-${i}`, timestamp: i });
  }

  const reply = events(service, 0);
  assert.equal(reply.events.length, 200);
  assert.equal(reply.events[0].seq, 6, '最早的 5 条已经被丢掉');
  assert.equal(reply.events.at(-1).seq, 205);
  assert.equal(reply.seq, 205);
});

test('R-05 since 写得不对时返回 400；其余的路径和方法返回 404', () => {
  const service = new DeviceService();
  service.open(KV_DIR);

  for (const query of ['', 'since=', 'since=abc', 'since=-1', 'since=1.5', 'from=3']) {
    const reply = handleOneConnectRequest(service, 'GET', '/oneconnect/events', query);
    assert.equal(reply.status, 400, `查询串 ${JSON.stringify(query)}`);
    assert.deepEqual(JSON.parse(reply.body), { ok: false, error: 'since 必须是不小于 0 的整数' });
  }

  const unknown = handleOneConnectRequest(service, 'GET', '/oneconnect/unknown', '');
  assert.equal(unknown.status, 404);
  assert.deepEqual(JSON.parse(unknown.body), { ok: false, error: '接口不存在' });
  // 这两个查询只读：用 POST 访问同样按接口不存在处理
  assert.equal(handleOneConnectRequest(service, 'POST', '/oneconnect/devices', '').status, 404);
  assert.equal(handleOneConnectRequest(service, 'DELETE', '/oneconnect/events', 'since=0').status, 404);
});

test('R-06 编号的批次：同一个服务里不变，服务重新创建后改变', async () => {
  const first = new DeviceService();
  first.open(KV_DIR);
  const before = handleOneConnectRequest(first, 'GET', '/oneconnect/events', 'since=0').body;
  pushEvent({ type: 'personPassed', udid: 'device-1', eventId: 'evt-1', timestamp: 1 });
  const after = handleOneConnectRequest(first, 'GET', '/oneconnect/events', 'since=0').body;
  assert.equal(JSON.parse(before).epoch, JSON.parse(after).epoch, '同一个服务里不变');

  // 应用重启：服务重新创建，编号从 1 重新开始，批次改变
  await new Promise((resolve) => setTimeout(resolve, 2));
  const second = new DeviceService();
  second.open(KV_DIR);
  const restarted = JSON.parse(handleOneConnectRequest(second, 'GET', '/oneconnect/events', 'since=0').body);
  assert.notEqual(restarted.epoch, JSON.parse(after).epoch, '服务重新创建后改变');
  assert.deepEqual(restarted.events, [], '编号从 1 重新开始，之前记下的上报不再有');
});
