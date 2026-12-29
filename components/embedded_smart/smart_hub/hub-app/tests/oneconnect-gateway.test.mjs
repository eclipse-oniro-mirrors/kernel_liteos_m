// 应用的本地接口把 /oneconnect/ 开头的请求交给 OneConnectRoutes（AgentGateway.ets 里的那一处改动）。
// 运行真实的 AgentGateway.ets 和 DeviceService.ets，只把原生桥和 OpenHarmony 的接口换成替身：不访问网络。
// 请求从接口的解析函数进入，与真实的请求走同一条路径。运行方法见 tests/load-ets.mjs 的开头。
//
// 用例：
//   G-01  GET /oneconnect/devices：返回已接入的设备和在线状态
//   G-02  GET /oneconnect/events?since=<序号>：查询串交给了处理查询的函数
//   G-03  since 写得不对时返回 400；/oneconnect/ 下其余的路径返回 404，响应体的写法与其他接口相同
//   G-04  其余的接口照旧：/health 正常，不认识的路径返回 404
import test from 'node:test';
import assert from 'node:assert/strict';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { AGENT_DIR, aliases, sourceUrl } from './load-ets.mjs';
import { resetWorld } from './stubs/world.mjs';
import { bridge, pushEvent, resetBridge } from './stubs/oneconnect-native.mjs';

const ONECONNECT_DIR = path.resolve(AGENT_DIR, '../oneconnect').replace(/\\/g, '/');
aliases.set(ONECONNECT_DIR + '/OneConnectNative.ets', new URL('./stubs/oneconnect-native.mjs', import.meta.url).href);

const { AgentGateway } = await import(sourceUrl('AgentGateway.ets'));
const { DeviceService } = await import(pathToFileURL(ONECONNECT_DIR + '/DeviceService.ets').href);

/** 调用方的一条连接：记录网关写回来的内容 */
function connection() {
  const sent = [];
  const client = {
    async send(options) {
      sent.push(Buffer.from(options.data).toString('utf8'));
    },
    off() {},
    async close() {}
  };
  const state = { client, data: new Uint8Array(0), handled: false, broken: false, onBroken: () => {}, pending: Promise.resolve() };
  return { state, sent };
}

/** 把网关写回的内容拆成状态码和响应体 */
function parse(sent) {
  const raw = sent.join('');
  const separator = raw.indexOf('\r\n\r\n');
  return { status: Number(raw.slice(0, separator).split(' ')[1]), payload: raw.slice(separator + 4) };
}

/** 像接口的入口一样处理一条请求：先从收到的数据中解析出请求，再处理 */
async function call(gateway, method, target) {
  const link = connection();
  const request = gateway.parseRequest(new TextEncoder().encode(`${method} ${target} HTTP/1.1\r\nHost: 127.0.0.1:8766\r\n\r\n`));
  await gateway.handleRequest(link.state, request);
  return parse(link.sent);
}

test.beforeEach(() => {
  resetWorld();
  resetBridge();
  const service = DeviceService.getInstance();
  service.close();
  service.open('/data/storage/el2/base/files/oneconnect');
});

test.afterEach(() => {
  DeviceService.getInstance().close();
});

test('G-01 GET /oneconnect/devices：返回已接入的设备和在线状态', async () => {
  bridge().snapshot = { paired: [
    { udid: 'device-1', prodId: '00414', typeLabel: '摄像头', displayName: '摄像头 12*78', deviceSn: 'SN-1', baseUrl: 'http://192.168.137.20:80', state: 'online' }
  ], discovered: [] };

  const reply = await call(new AgentGateway(), 'GET', '/oneconnect/devices');

  assert.equal(reply.status, 200);
  assert.deepEqual(JSON.parse(reply.payload), {
    ok: true,
    running: true,
    devices: [{ udid: 'device-1', name: '摄像头 12*78', type: '摄像头', online: true }]
  });
});

test('G-02 GET /oneconnect/events?since=<序号>：查询串交给了处理查询的函数', async () => {
  pushEvent({ type: 'personPassed', udid: 'device-1', eventId: 'evt-1', timestamp: 1000 });
  pushEvent({ type: 'personPassed', udid: 'device-1', eventId: 'evt-2', timestamp: 2000 });
  const gateway = new AgentGateway();

  const all = await call(gateway, 'GET', '/oneconnect/events?since=0');
  assert.equal(all.status, 200);
  assert.deepEqual(JSON.parse(all.payload).events.map((event) => event.eventId), ['evt-1', 'evt-2']);

  const rest = await call(gateway, 'GET', '/oneconnect/events?since=1');
  const { epoch, ...body } = JSON.parse(rest.payload);
  assert.ok(Number.isInteger(epoch), '应答带有编号的批次 epoch');
  assert.deepEqual(body, {
    ok: true,
    seq: 2,
    events: [{ seq: 2, type: 'personPassed', udid: 'device-1', eventId: 'evt-2', wakeId: '', score: 0, loudness: 0, timestamp: 2000 }]
  });
});

test('G-03 since 写得不对时返回 400；/oneconnect/ 下其余的路径返回 404，响应体的写法与其他接口相同', async () => {
  const gateway = new AgentGateway();

  const bad = await call(gateway, 'GET', '/oneconnect/events');
  assert.equal(bad.status, 400);
  assert.deepEqual(JSON.parse(bad.payload), { ok: false, error: 'since 必须是不小于 0 的整数' });

  const unknown = await call(gateway, 'GET', '/oneconnect/unknown');
  assert.equal(unknown.status, 404);
  assert.deepEqual(JSON.parse(unknown.payload), { ok: false, error: '接口不存在' });
});

test('G-04 其余的接口照旧：/health 正常，不认识的路径返回 404', async () => {
  const gateway = new AgentGateway();
  gateway.isReady = () => true;

  const health = await call(gateway, 'GET', '/health');
  assert.equal(health.status, 200);
  assert.deepEqual(JSON.parse(health.payload), { ok: true, state: 'idle', busy: false });

  const unknown = await call(gateway, 'GET', '/not-a-route');
  assert.equal(unknown.status, 404);
  assert.deepEqual(JSON.parse(unknown.payload), { ok: false, error: '接口不存在' });
});
