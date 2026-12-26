// 模拟设备适配器（03 §4.5）。适配器的标识为 simulated。
//
// 它读取 device/simulated-devices.json 中描述的设备和设备组并登记，启动后每 60 秒重新上报一次所有设备的完整状态。
// 收到 send 时，它修改模拟设备的状态，并在 200 毫秒后上报。
// 测试时可以直接调用 setState 模拟设备状态变化，调用 emitEvent 模拟设备上报事件。
import fs from 'node:fs';
import path from 'node:path';
import type { DeviceId, PropertyValue, Recorder, RoomId } from '../common/types.ts';
import { backupFile, ensureDefaultFile, loadJsonFile } from '../common/file-store.ts';
import type { AdapterContext, DeviceAdapter, Frame } from './adapter.ts';
import type { EventDef, FunctionPointDef, PropertyDef } from './types.ts';

export interface SimulatedDevice {
  deviceId: DeviceId;
  name: string;
  type: string;
  room: RoomId;
  properties: PropertyDef[];
  functionPoints: FunctionPointDef[];
  events: EventDef[];
  /** 各属性的初始值；没有给出的属性按类型取默认值 */
  initial?: Record<string, PropertyValue>;
}

export interface SimulatedGroup {
  groupId: string;
  name: string;
  room: RoomId;
  deviceIds: DeviceId[];
}

export interface SimulatedFile {
  formatVersion?: number;
  devices: SimulatedDevice[];
  groups: SimulatedGroup[];
}

export const SIMULATED_FILE = path.join('device', 'simulated-devices.json');
export const DEFAULT_REPORT_DELAY_MS = 200;
export const DEFAULT_REFRESH_MS = 60000;

/** 属性没有给出初始值时：布尔取 false，数值取下限（没有下限取 0），字符串取第一个可取值 */
export function initialPropertyValue(property: PropertyDef): PropertyValue {
  switch (property.type) {
    case 'boolean':
      return false;
    case 'number':
      return property.min ?? 0;
    default:
      return property.values?.[0] ?? '';
  }
}

export class SimulatedAdapter implements DeviceAdapter {
  readonly id = 'simulated';
  readonly #file: string;
  readonly #defaultSource: string;
  readonly #log: Recorder;
  readonly #reportDelayMs: number;
  readonly #refreshMs: number;
  #ctx: AdapterContext | undefined;
  #devices = new Map<DeviceId, SimulatedDevice>();
  #state = new Map<DeviceId, Record<string, PropertyValue>>();
  #refreshTimer: NodeJS.Timeout | undefined;

  constructor(options: { file: string; defaultsDir: string; log: Recorder; reportDelayMs?: number; refreshMs?: number }) {
    this.#file = options.file;
    this.#defaultSource = path.join(options.defaultsDir, 'device', 'simulated-devices.json');
    this.#log = options.log;
    this.#reportDelayMs = options.reportDelayMs ?? DEFAULT_REPORT_DELAY_MS;
    this.#refreshMs = options.refreshMs ?? DEFAULT_REFRESH_MS;
  }

  /** 这台适配器管理的设备 */
  listSimulatedDevices(): SimulatedDevice[] {
    return [...this.#devices.values()];
  }

  getFrame(roomId: RoomId): Frame | null {
    const camera = [...this.#devices.values()].find((device) => device.type === 'camera' && device.room === roomId);
    if (!camera) return null;
    // 模拟画面：一段确定性的字节序列，首尾是 JPEG 的标记。它不是可以解码的图片，只用来验证流程
    const width = 64;
    const height = 48;
    const data = new Uint8Array(width * height * 3 + 4);
    data[0] = 0xff;
    data[1] = 0xd8;
    for (let i = 0; i < width * height * 3; i += 1) {
      data[i + 2] = (i * 31 + camera.deviceId.length * 7) & 0xff;
    }
    data[data.length - 2] = 0xff;
    data[data.length - 1] = 0xd9;
    return { width, height, format: 'jpeg', data };
  }

  async start(ctx: AdapterContext): Promise<void> {
    this.#ctx = ctx;
    const description = this.#load();
    this.#devices.clear();
    this.#state.clear();
    const now = Date.now();
    for (const device of description.devices) {
      this.#devices.set(device.deviceId, device);
      const values: Record<string, PropertyValue> = {};
      for (const property of device.properties) values[property.name] = device.initial?.[property.name] ?? initialPropertyValue(property);
      this.#state.set(device.deviceId, values);
      ctx.registerDevice(
        { deviceId: device.deviceId, name: device.name, type: device.type, room: device.room, adapter: this.id, online: false, registeredAt: now, lastSeenAt: 0 },
        { deviceId: device.deviceId, properties: device.properties, functionPoints: device.functionPoints, events: device.events },
      );
    }
    for (const group of description.groups) ctx.registerGroup(group);
    for (const device of description.devices) {
      ctx.setOnline(device.deviceId, true);
      ctx.reportState(device.deviceId, { ...this.#state.get(device.deviceId) });
    }
    this.#refreshTimer = setInterval(() => this.#refresh(), this.#refreshMs);
    this.#refreshTimer.unref?.();
  }

  async stop(): Promise<void> {
    if (this.#refreshTimer !== undefined) clearInterval(this.#refreshTimer);
    this.#refreshTimer = undefined;
    this.#ctx = undefined;
  }

  /** 收到设置指令：修改模拟设备的状态，稍后上报 */
  async send(deviceId: DeviceId, set: Record<string, PropertyValue>): Promise<void> {
    if (!this.#ctx) throw new Error('模拟适配器没有启动');
    const device = this.#devices.get(deviceId);
    if (!device) throw new Error(`模拟设备不存在：${deviceId}`);
    const state = this.#state.get(deviceId)!;
    const names = new Set(device.functionPoints.map((point) => point.name));
    const applied: Record<string, PropertyValue> = {};
    for (const [name, value] of Object.entries(set)) {
      if (names.has(name)) {
        state[name] = value;
        applied[name] = value;
      }
    }
    const ctx = this.#ctx;
    setTimeout(() => ctx.reportState(deviceId, applied), this.#reportDelayMs);
  }

  /** 测试用：直接设置设备的状态，立即上报。效果相当于设备自己发生了变化 */
  setState(deviceId: DeviceId, values: Record<string, PropertyValue>): void {
    if (!this.#ctx) throw new Error('模拟适配器没有启动');
    const state = this.#state.get(deviceId);
    if (!state) throw new Error(`模拟设备不存在：${deviceId}`);
    Object.assign(state, values);
    this.#ctx.reportState(deviceId, { ...values });
  }

  /** 测试用：让设备上报一个事件 */
  emitEvent(deviceId: DeviceId, name: string, params?: Record<string, PropertyValue>): void {
    if (!this.#ctx) throw new Error('模拟适配器没有启动');
    if (!this.#devices.has(deviceId)) throw new Error(`模拟设备不存在：${deviceId}`);
    this.#ctx.reportEvent(deviceId, name, params);
  }

  /** 每 60 秒重新上报一次所有设备的完整状态 */
  #refresh(): void {
    if (!this.#ctx) return;
    for (const [deviceId, values] of this.#state) this.#ctx.reportState(deviceId, { ...values });
  }

  /** 读取模拟设备的描述。数据目录里没有这个文件时写入一份默认内容；文件损坏时备份并改用默认内容 */
  #load(): SimulatedFile {
    const fallback = (): SimulatedFile => {
      const parsed = JSON.parse(fs.readFileSync(this.#defaultSource, 'utf8')) as SimulatedFile;
      return { devices: parsed.devices ?? [], groups: parsed.groups ?? [] };
    };
    const outcome = loadJsonFile<SimulatedFile>(this.#file);
    if (outcome.status === 'missing') {
      const written = ensureDefaultFile(this.#file, this.#defaultSource);
      if (written === 'failed') this.#log.error('写入默认的模拟设备描述失败', { file: this.#file });
      return fallback();
    }
    if (outcome.status === 'corrupt' || !Array.isArray(outcome.data.devices)) {
      this.#log.error('模拟设备的描述文件无法读取，已备份原文件并改用默认内容', { file: this.#file, reason: outcome.status === 'corrupt' ? outcome.error : 'devices 不是列表' });
      try {
        backupFile(this.#file);
      } catch (error) {
        this.#log.error('备份模拟设备的描述文件失败', { file: this.#file, error: String((error as Error).message) });
      }
      return fallback();
    }
    const data = outcome.data;
    return {
      devices: data.devices.filter((device) => device && typeof device.deviceId === 'string' && Array.isArray(device.properties)),
      groups: Array.isArray(data.groups) ? data.groups : [],
    };
  }
}
