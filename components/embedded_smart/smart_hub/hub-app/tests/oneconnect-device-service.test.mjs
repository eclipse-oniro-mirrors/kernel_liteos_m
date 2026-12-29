// 设备管理服务（oneconnect/DeviceService.ets）：什么时候启动和停止设备管理，事件怎样送给各个页面。
// 在电脑上运行真实的 DeviceService.ets，只把原生桥换成替身：不扫描局域网，也不访问网络。
// 运行方法见 tests/load-ets.mjs 的开头。
//
// 用例：
//   S1-01  打开时启动设备管理，事件送给每一个监听者
//   S1-02  重复打开不重复启动
//   S1-03  关闭后停止，不再送出事件
//   S1-04  启动失败时报告扫描失败，再次打开时重新尝试
//   S1-05  页面不再需要事件后不再收到
//   S1-06  没有运行时，扫描、配对、移除不做任何事，快照是空的
import test from 'node:test';
import assert from 'node:assert/strict';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { AGENT_DIR, aliases } from './load-ets.mjs';
import { bridge, callCount, pushEvent, resetBridge } from './stubs/oneconnect-native.mjs';

const ONECONNECT_DIR = path.resolve(AGENT_DIR, '../oneconnect').replace(/\\/g, '/');
aliases.set(ONECONNECT_DIR + '/OneConnectNative.ets', new URL('./stubs/oneconnect-native.mjs', import.meta.url).href);

const { DeviceService } = await import(pathToFileURL(ONECONNECT_DIR + '/DeviceService.ets').href);

/** 一个记下所收到事件的监听者 */
function recorder() {
  const events = [];
  const listen = (event) => {
    events.push(event.type);
  };
  listen.events = events;
  return listen;
}

test.beforeEach(() => {
  resetBridge();
});

test('S1-01 打开时启动设备管理，事件送给每一个监听者', () => {
  const service = new DeviceService();
  const home = recorder();
  const page = recorder();
  service.addListener(home);
  service.addListener(page);

  service.open('/data/storage/el2/base/files/oneconnect');

  assert.deepEqual(bridge().calls, [
    ['setEventCallback'],
    ['init', '/data/storage/el2/base/files/oneconnect'],
    ['setProtocolLogLevel', 1]
  ]);
  // 启动后送出一条 changed，页面据此取出已接入设备的列表
  assert.deepEqual(home.events, ['changed']);
  assert.deepEqual(page.events, ['changed']);

  pushEvent({ type: 'scanFinished', count: 2 });
  pushEvent({ type: 'pairFailed', udid: 'device-1', code: -393196, msg: '' });

  assert.deepEqual(home.events, ['changed', 'scanFinished', 'pairFailed']);
  assert.deepEqual(page.events, ['changed', 'scanFinished', 'pairFailed']);
  assert.equal(service.isRunning(), true);
});

test('S1-02 重复打开不重复启动', () => {
  const service = new DeviceService();
  service.open('/data/storage/el2/base/files/oneconnect');
  service.open('/data/storage/el2/base/files/oneconnect');

  assert.equal(callCount('init'), 1);
});

test('S1-03 关闭后停止，不再送出事件', () => {
  const service = new DeviceService();
  const page = recorder();
  service.addListener(page);
  service.open('/data/storage/el2/base/files/oneconnect');

  service.close();

  assert.deepEqual(bridge().calls.at(-1), ['release']);
  assert.equal(service.isRunning(), false);
  assert.deepEqual(page.events, ['changed']);

  pushEvent({ type: 'scanFinished', count: 1 });
  assert.deepEqual(page.events, ['changed']);
});

test('S1-04 启动失败时报告扫描失败，再次打开时重新尝试', () => {
  const service = new DeviceService();
  const page = recorder();
  service.addListener(page);
  bridge().initResult = -7;

  service.open('/data/storage/el2/base/files/oneconnect');

  assert.equal(service.isRunning(), false);
  assert.equal(service.startResult(), -7);
  assert.deepEqual(page.events, ['scanFailed']);
  assert.equal(callCount('release'), 1, '启动失败后应当释放已经登记的事件回调');

  // 首页消失后再次出现：先关闭，再打开
  bridge().initResult = 0;
  service.close();
  service.open('/data/storage/el2/base/files/oneconnect');

  assert.equal(service.isRunning(), true);
  assert.equal(service.startResult(), 0);
  assert.equal(callCount('init'), 2);
  assert.deepEqual(page.events, ['scanFailed', 'changed']);
});

test('S1-05 页面不再需要事件后不再收到', () => {
  const service = new DeviceService();
  const home = recorder();
  const page = recorder();
  service.addListener(home);
  service.addListener(page);
  service.open('/data/storage/el2/base/files/oneconnect');

  service.removeListener(page);
  pushEvent({ type: 'scanFinished', count: 1 });

  assert.deepEqual(home.events, ['changed', 'scanFinished']);
  assert.deepEqual(page.events, ['changed']);
});

test('S1-06 没有运行时，扫描、配对、移除不做任何事，快照是空的', () => {
  const service = new DeviceService();

  service.startScan();
  service.pairDevice('device-1');
  service.removeDevice('device-1');
  assert.deepEqual(bridge().calls, []);
  assert.deepEqual(service.getSnapshot(), { paired: [], discovered: [] });
});
