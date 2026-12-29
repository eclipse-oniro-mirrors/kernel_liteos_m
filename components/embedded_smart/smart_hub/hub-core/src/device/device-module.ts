// 端侧设备管理模块入口（03 §4.1、§5）：设备上下线、状态上报、设备事件的发出，以及提供给其他模块的查询和控制接口。
import path from 'node:path';
import type { HubConfig } from '../common/config.ts';
import { IdGenerator, ID_PREFIX } from '../common/ids.ts';
import { LOG_KIND, type Logger } from '../common/log.ts';
import type { DeviceId, FetchLike, PropertyValue, Recorder, RoomId } from '../common/types.ts';
import type { AdapterContext, DeviceAdapter, Frame } from './adapter.ts';
import { DeviceControl } from './control.ts';
import { OneConnectAdapter } from './oneconnect-adapter.ts';
import { DEVICES_FILE, DeviceRegistry } from './registry.ts';
import { SIMULATED_FILE, SimulatedAdapter } from './simulated.ts';
import { DeviceEventBus, DeviceStateStore, type DeviceEventHandler } from './state.ts';
import type { ControlResult, DeviceCapability, DeviceCommand, DeviceEvent, DeviceFilter, DeviceMeta, DeviceState, GroupMeta } from './types.ts';

/** 每隔 10 秒检查一次所有在线设备 */
export const OFFLINE_CHECK_INTERVAL_MS = 10000;

export interface DeviceModuleOptions {
  dataDir: string;
  defaultsDir: string;
  config: HubConfig;
  logger: Logger;
  /** 适配器列表，默认是模拟适配器和 OneConnect 适配器 */
  adapters?: DeviceAdapter[];
  /** 发 HTTP 请求时使用的函数，测试时使用 */
  fetchImpl?: FetchLike;
}

export class DeviceModule implements AdapterContext {
  readonly log: Recorder;
  readonly registry: DeviceRegistry;
  readonly stateStore: DeviceStateStore;
  readonly controlTool: DeviceControl;
  readonly bus: DeviceEventBus;
  readonly #config: HubConfig;
  readonly #adapters: DeviceAdapter[];
  readonly #running = new Set<DeviceAdapter>();
  readonly #ids = new IdGenerator();
  readonly #allowed = new Map<DeviceId, Set<string>>();
  #checkTimer: NodeJS.Timeout | undefined;

  constructor(options: DeviceModuleOptions) {
    this.log = options.logger.scoped('device');
    this.#config = options.config;
    this.#adapters = options.adapters ?? [
      new SimulatedAdapter({ file: path.join(options.dataDir, SIMULATED_FILE), defaultsDir: options.defaultsDir, log: this.log }),
      // OneConnect 适配器：oneconnect.url 留空时不接入 OneConnect 设备
      ...(options.config.oneconnect.url === '' ? [] : [new OneConnectAdapter({ url: options.config.oneconnect.url, log: this.log, fetchImpl: options.fetchImpl })]),
    ];
    this.registry = new DeviceRegistry(path.join(options.dataDir, DEVICES_FILE), this.log);
    this.stateStore = new DeviceStateStore();
    this.bus = new DeviceEventBus(this.log);
    this.controlTool = new DeviceControl({
      registry: this.registry,
      adapterFor: (adapterId) => this.#adapters.find((adapter) => adapter.id === adapterId && this.#running.has(adapter)),
      config: options.config,
      log: this.log,
    });
  }

  /** 读取已登记的设备信息，启动各适配器。某个适配器启动失败时只记录错误，其他适配器照常工作 */
  async start(): Promise<void> {
    this.registry.load();
    for (const adapter of this.#adapters) {
      try {
        await adapter.start(this);
        this.#running.add(adapter);
      } catch (error) {
        this.log.error('适配器启动失败，这个适配器的设备保持离线', { adapter: adapter.id, error: String((error as Error).message) });
      }
    }
    this.#checkTimer = setInterval(() => this.checkOffline(), OFFLINE_CHECK_INTERVAL_MS);
    this.#checkTimer.unref?.();
  }

  /** 停止定时器，再停止适配器 */
  async stop(): Promise<void> {
    if (this.#checkTimer !== undefined) clearInterval(this.#checkTimer);
    this.#checkTimer = undefined;
    for (const adapter of this.#adapters) {
      try {
        await adapter.stop();
      } catch (error) {
        this.log.warn('停止适配器时出错', { adapter: adapter.id, error: String((error as Error).message) });
      }
    }
    this.#running.clear();
  }

  // ---- AdapterContext：适配器向模块上报数据 ----

  listDevices(filter?: DeviceFilter): DeviceMeta[] {
    return this.registry.listDevices(filter);
  }

  registerDevice(meta: DeviceMeta, capability: DeviceCapability): void {
    this.registry.registerDevice(meta, capability);
    this.#allowed.set(meta.deviceId, new Set(capability.properties.map((property) => property.name)));
  }

  unregisterDevice(deviceId: DeviceId): void {
    this.registry.unregisterDevice(deviceId);
    this.stateStore.remove(deviceId);
    this.#allowed.delete(deviceId);
  }

  registerGroup(group: GroupMeta): void {
    this.registry.registerGroup(group);
  }

  setOnline(deviceId: DeviceId, online: boolean): void {
    if (!this.registry.setOnline(deviceId, online)) return;
    this.log.log(online ? LOG_KIND.deviceOnline : LOG_KIND.deviceOffline, { deviceId });
  }

  reportState(deviceId: DeviceId, values: Record<string, PropertyValue>): void {
    const meta = this.registry.getDevice(deviceId);
    if (!meta) {
      this.log.warn('收到没有登记的设备的数据，已忽略', { deviceId });
      return;
    }
    // 离线期间收到的任何设备消息都会先把设备置为在线
    if (!meta.online) this.setOnline(deviceId, true);
    const now = Date.now();
    const changed = this.stateStore.apply(deviceId, values, this.#allowed.get(deviceId), now);
    this.registry.touch(deviceId, now);
    if (changed.length === 0) return;
    const origin = this.controlTool.hasPending(deviceId, now) ? 'hub' : 'external';
    for (const change of changed) {
      this.bus.emit({ id: this.#ids.next(ID_PREFIX.deviceEvent), kind: 'state', deviceId, name: change.name, value: change.value, prev: change.prev, origin, ts: now });
    }
    this.controlTool.clearPending(deviceId);
  }

  reportEvent(deviceId: DeviceId, name: string, params?: Record<string, PropertyValue>): void {
    const meta = this.registry.getDevice(deviceId);
    if (!meta) {
      this.log.warn('收到没有登记的设备的事件，已忽略', { deviceId, name });
      return;
    }
    const declared = this.registry.getCapability(deviceId)?.events.some((event) => event.name === name);
    if (!declared) {
      this.log.warn('设备上报了没有声明的事件，已忽略', { deviceId, name });
      return;
    }
    if (!meta.online) this.setOnline(deviceId, true);
    const now = Date.now();
    this.registry.touch(deviceId, now);
    this.bus.emit({ id: this.#ids.next(ID_PREFIX.deviceEvent), kind: 'event', deviceId, name, value: true, params, origin: 'external', ts: now });
  }

  // ---- 提供给其他模块的接口（03 §3.2） ----

  /** 检查所有在线设备，超过 offlineTimeoutMs 没有消息的置为离线 */
  checkOffline(): void {
    const now = Date.now();
    for (const deviceId of this.registry.markOffline(this.#config.offlineTimeoutMs, now)) {
      this.log.log(LOG_KIND.deviceOffline, { deviceId, idleMs: now - (this.registry.getDevice(deviceId)?.lastSeenAt ?? now) });
    }
  }

  listGroups(): GroupMeta[] {
    return this.registry.listGroups();
  }

  getDevice(deviceId: DeviceId): DeviceMeta | undefined {
    return this.registry.getDevice(deviceId);
  }

  /** 按组标识查设备组。场景 DSL 中写的是 group.<组标识>：组标识本身带 group. 前缀时（如 group.kitchen_lights），两种写法都能查到 */
  getGroup(groupId: string): GroupMeta | undefined {
    return this.registry.getGroup(groupId) ?? this.registry.getGroup(`group.${groupId}`);
  }

  getCapability(deviceId: DeviceId): DeviceCapability | undefined {
    return this.registry.getCapability(deviceId);
  }

  getState(deviceId: DeviceId): DeviceState | undefined {
    return this.stateStore.getState(deviceId);
  }

  /** 订阅设备事件，返回取消订阅的函数 */
  onEvent(callback: DeviceEventHandler): () => void {
    return this.bus.onEvent(callback);
  }

  /** 返回该房间一帧画面，没有摄像头时返回 null */
  getFrame(roomId: RoomId): Frame | null {
    for (const adapter of this.#adapters) {
      if (!this.#running.has(adapter) || !adapter.getFrame) continue;
      const frame = adapter.getFrame(roomId);
      if (frame) return frame;
    }
    return null;
  }

  /** 校验并下发设置指令 */
  control(command: DeviceCommand): Promise<ControlResult> {
    return this.controlTool.control(command);
  }

  /** 正在运行的适配器的标识 */
  runningAdapters(): string[] {
    return [...this.#running].map((adapter) => adapter.id);
  }

  /** 模拟适配器（存在时），测试时用它直接设置设备的状态 */
  get simulated(): SimulatedAdapter | undefined {
    return this.#adapters.find((adapter) => adapter instanceof SimulatedAdapter) as SimulatedAdapter | undefined;
  }
}

export type { DeviceEvent };
