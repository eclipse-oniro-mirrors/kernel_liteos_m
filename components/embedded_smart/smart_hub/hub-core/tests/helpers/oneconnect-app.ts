// OneConnect 适配器的测试辅助：应用（hub-app）本机接口的替身，以及带着这个适配器的设备管理模块。
// 替身按测试设置的内容回答两个查询，也可以模拟没有应答、返回错误的状态码。不访问网络。
import path from 'node:path';
import type { FetchLike, LogRecord } from '../../src/common/types.ts';
import { DEFAULT_CONFIG, type HubConfig } from '../../src/common/config.ts';
import { Logger } from '../../src/common/log.ts';
import { DeviceModule } from '../../src/device/device-module.ts';
import type { DeviceEvent } from '../../src/device/types.ts';
import { OneConnectAdapter } from '../../src/device/oneconnect-adapter.ts';
import { DEFAULTS_DIR, makeTempDir, removeDir, useFakeTime } from './harness.ts';

export interface AppDevice {
  udid: string;
  name: string;
  type: string;
  online: boolean;
}

interface AppReport {
  seq: number;
  type: string;
  udid: string;
  eventId?: string;
  wakeId?: string;
  score?: number;
  loudness?: number;
  timestamp?: number;
}

/** 应用（hub-app）的本机接口的替身 */
export class FakeApp {
  readonly url = 'http://127.0.0.1:8766';
  /** 设备管理是否在运行 */
  running = true;
  devices: AppDevice[] = [];
  reports: AppReport[] = [];
  /** 应用没有应答 */
  down = false;
  /** 应答的 HTTP 状态码；0 表示正常应答 */
  status = 0;
  /** 设备上报编号的批次；模拟应用重启时把它加 1 */
  epoch = 1;
  /** 收到的查询，路径和查询串 */
  queries: string[] = [];
  readonly fetch: FetchLike = async (input) => {
    const url = new URL(input instanceof URL ? input.href : input);
    this.queries.push(url.pathname + url.search);
    if (this.down) throw new Error('connect ECONNREFUSED 127.0.0.1:8766');
    if (this.status !== 0) return { ok: false, status: this.status, text: async () => '{"ok":false,"error":"接口不存在"}' };
    if (url.pathname === '/oneconnect/devices') {
      const body = JSON.stringify({ ok: true, running: this.running, devices: this.running ? this.devices : [] });
      return { ok: true, status: 200, text: async () => body };
    }
    const since = Number(url.searchParams.get('since'));
    const events = this.reports.filter((report) => report.seq > since);
    const body = JSON.stringify({ ok: true, epoch: this.epoch, seq: this.reports.at(-1)?.seq ?? 0, events });
    return { ok: true, status: 200, text: async () => body };
  };
}

export const CAMERA_A: AppDevice = { udid: 'cam-a', name: '门口摄像头', type: '摄像头', online: true };
export const CAMERA_B: AppDevice = { udid: 'cam-b', name: '客厅摄像头', type: '摄像头', online: false };

export interface Rig {
  device: DeviceModule;
  app: FakeApp;
  events: DeviceEvent[];
  logger: Logger;
  config: HubConfig;
  dir: string;
}

/** 启动设备管理模块，适配器向 app 查询。prepare 在启动之前调用，用来设置应用的初始状态 */
export function rig(t: { after(fn: () => unknown): void }, devices: AppDevice[], prepare?: (app: FakeApp) => void): Rig {
  useFakeTime();
  const dir = makeTempDir();
  const logger = new Logger(path.join(dir, 'logs'));
  const config: HubConfig = structuredClone(DEFAULT_CONFIG);
  const app = new FakeApp();
  app.devices = devices.map((device) => ({ ...device }));
  prepare?.(app);
  const adapter = new OneConnectAdapter({ url: app.url, log: logger.scoped('device'), fetchImpl: app.fetch });
  const device = new DeviceModule({ dataDir: dir, defaultsDir: DEFAULTS_DIR, config, logger, adapters: [adapter] });
  const events: DeviceEvent[] = [];
  device.onEvent((event) => events.push(event));
  t.after(async () => {
    await device.stop();
    await logger.close();
    removeDir(dir);
  });
  void device.start();
  return { device, app, events, logger, config, dir };
}

/** 指定类型的日志记录。日志是每 5 秒写一次文件的，正在写的那一批用 read 读不到，所以先等它写完 */
export async function records(logger: Logger, kind: string): Promise<LogRecord[]> {
  await logger.flush();
  return logger.read(0, Date.now() + 1, [kind]);
}

/** 适配器转交的设备事件：[设备标识, 事件名, 参数] */
export function forwarded(r: Rig): [string, string, Record<string, unknown>][] {
  return r.events.filter((event) => event.kind === 'event').map((event) => [event.deviceId, event.name, event.params ?? {}]);
}
