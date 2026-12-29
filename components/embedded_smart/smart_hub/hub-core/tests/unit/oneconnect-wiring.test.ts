// OneConnect 适配器接入设备管理模块之后的单元测试：TC-OC-14、TC-OC-15。
// 运行真实的适配器和设备管理模块，只把应用的本机接口换成替身（tests/helpers/oneconnect-app.ts）。不访问网络。
//
//   TC-OC-14  上次运行时登记、之后在应用里被移除的设备，再次启动后注销
//   TC-OC-15  设备管理模块默认带上 OneConnect 适配器；oneconnect.url 留空时不带，写得不合法时使用默认值
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { DEFAULT_CONFIG, loadConfig } from '../../src/common/config.ts';
import { Logger } from '../../src/common/log.ts';
import { DeviceModule } from '../../src/device/device-module.ts';
import { OneConnectAdapter } from '../../src/device/oneconnect-adapter.ts';
import { CAMERA_A, CAMERA_B, FakeApp, records, rig } from '../helpers/oneconnect-app.ts';
import { DEFAULTS_DIR, flush, makeTempDir, removeDir, resetTimersAfterEach } from '../helpers/harness.ts';

resetTimersAfterEach();

test('TC-OC-14 上次运行时登记、之后在应用里被移除的设备，在这次启动后注销；仍在的设备保留登记时间', async (t) => {
  // 第一次运行：应用里有两台设备
  const first = rig(t, [CAMERA_A, CAMERA_B]);
  await flush();
  const registeredAt = first.device.getDevice('oneconnect.cam-a')?.registeredAt;
  await first.device.stop();

  // 中枢服务没有运行的期间，应用里移除了一台设备。用同一个数据目录再启动一次
  const again = new FakeApp();
  again.devices = [CAMERA_A];
  const device = new DeviceModule({ dataDir: first.dir, defaultsDir: DEFAULTS_DIR, config: first.config, logger: first.logger, adapters: [new OneConnectAdapter({ url: again.url, log: first.logger.scoped('device'), fetchImpl: again.fetch })] });
  t.after(async () => {
    await device.stop();
  });
  await device.start();
  await flush();
  assert.deepEqual(device.listDevices().map((meta) => meta.deviceId), ['oneconnect.cam-a'], '已经被移除的设备被注销');
  assert.equal(device.getDevice('oneconnect.cam-a')?.registeredAt, registeredAt, '仍在的设备没有被重新登记');
  assert.equal((await records(first.logger, 'device_registered')).length, 2, '没有多余的登记日志');
});

test('TC-OC-15 设备管理模块默认带上 OneConnect 适配器；oneconnect.url 留空时不带，写得不合法时使用默认值', async (t) => {
  const dir = makeTempDir();
  const logger = new Logger(path.join(dir, 'logs'));
  t.after(async () => {
    await logger.close();
    removeDir(dir);
  });

  // 默认值
  assert.equal(loadConfig(dir, logger.scoped('test')).oneconnect.url, 'http://127.0.0.1:8766');
  // 留空：不接入 OneConnect 设备
  fs.writeFileSync(path.join(dir, 'config.json'), JSON.stringify({ oneconnect: { url: '' } }));
  const empty = loadConfig(dir, logger.scoped('test'));
  assert.equal(empty.oneconnect.url, '');
  // 写得不合法：使用默认值，并写一条警告日志
  fs.writeFileSync(path.join(dir, 'config.json'), JSON.stringify({ oneconnect: { url: 'not a url' } }));
  assert.equal(loadConfig(dir, logger.scoped('test')).oneconnect.url, 'http://127.0.0.1:8766');
  const warnings = await records(logger, 'warn');
  assert.equal(warnings.length, 1);
  assert.equal((warnings[0].data as { key: string }).key, 'oneconnect.url');

  // 默认的适配器：模拟适配器和 OneConnect 适配器。应用没有应答也不影响启动
  const queries: string[] = [];
  const unreachable = async (input: string | URL): Promise<{ ok: boolean; status: number; text(): Promise<string> }> => {
    queries.push(input instanceof URL ? input.href : input);
    throw new Error('connect ECONNREFUSED 127.0.0.1:8766');
  };
  const config = structuredClone(DEFAULT_CONFIG);
  const withOneConnect = new DeviceModule({ dataDir: dir, defaultsDir: DEFAULTS_DIR, config, logger, fetchImpl: unreachable });
  await withOneConnect.start();
  try {
    assert.deepEqual(withOneConnect.runningAdapters(), ['simulated', 'oneconnect']);
    assert.ok(withOneConnect.listDevices().some((meta) => meta.adapter === 'simulated'), '模拟适配器照旧工作');
    assert.ok(queries.some((url) => url.endsWith('/oneconnect/devices')), 'OneConnect 适配器向应用查询设备列表');
    assert.ok(queries.some((url) => url.includes('/oneconnect/events?since=')), '也查询设备上报');
    assert.equal((await records(logger, 'error')).length, 0, '应用没有应答不算适配器启动失败');
  } finally {
    await withOneConnect.stop();
  }

  // oneconnect.url 留空：只有模拟适配器，也不向应用查询
  const asked = queries.length;
  config.oneconnect.url = '';
  const withoutOneConnect = new DeviceModule({ dataDir: dir, defaultsDir: DEFAULTS_DIR, config, logger, fetchImpl: unreachable });
  t.after(() => withoutOneConnect.stop());
  await withoutOneConnect.start();
  assert.deepEqual(withoutOneConnect.runningAdapters(), ['simulated']);
  assert.equal(queries.length, asked);
});

