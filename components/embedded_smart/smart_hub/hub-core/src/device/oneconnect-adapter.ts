// OneConnect 适配器：把应用（hub-app）通过 OneConnect 接入的设备登记到设备管理模块，并转交这些设备上报的事件。
//
// 这些设备由应用里的设备管理负责发现、配对和保持连接，中枢服务不直接连接它们。适配器定时向应用的本机接口
// 发两个只读查询（接口的说明见 hub-app/entry/src/main/ets/oneconnect/OneConnectRoutes.ets）：
//   GET <oneconnect.url>/oneconnect/devices              已接入的设备，以及各自在不在线
//   GET <oneconnect.url>/oneconnect/events?since=<序号>   序号之后设备上报的事件
//
// 行为：
// - 启动后立即各查询一次，之后每 EVENT_POLL_MS 取一次事件、每 DEVICE_POLL_MS 取一次设备列表。
//   上一次还没有结束时不再发下一次。应用没有应答、应答的状态码不是 2xx 或者内容不符合格式时，记一条日志并在
//   下一轮再试：中枢服务可能先于应用开始运行（例如在电脑上单独运行），应用的版本里也可能还没有这两个查询；
//   应用恢复应答时再记一条。停止时中止还在进行的查询。
// - 设备：设备标识是 oneconnect.<udid>。通过 OneConnect 接入的设备目前都是摄像头，类型记为 camera；
//   OneConnect 的设备没有房间的概念，房间记为 unassigned。设备没有可以设置的功能点；在线状态记在设备的
//   元信息里，所以不再声明一个重复的属性。
// - 在线状态：以设备管理给出的为准。在线的设备每取一次设备列表就上报一次状态，设备由此保持在线
//   （设备管理模块把超过 offlineTimeoutMs 没有消息的设备判为离线）。
// - 设备的增减：应用里新出现的设备登记一次，应用里已经没有的设备注销，包括上次运行时登记、之后被移除的设备。
//   应用里的设备管理没有启动时不改动已登记的设备。
// - 事件：有人经过（personPassed）和唤醒上报（wakeReported）换成这里的设备标识后转交，参数原样保留，其余类型的不转交。
//   设备还没有登记时收到的上报先记下，等设备列表更新之后再转交。启动后第一次取事件只用来对齐应用当前的序号，
//   更早的事件不转交。应用重启后序号从 1 重新开始，之后的上报照常转交。
import type { DeviceId, FetchLike, PropertyValue, Recorder, RoomId } from '../common/types.ts';
import { httpRequest } from '../common/http-client.ts';
import type { AdapterContext, DeviceAdapter } from './adapter.ts';
import type { DeviceCapability, EventDef, ParamDef } from './types.ts';

/** 设备标识的前缀：oneconnect.<udid> */
export const DEVICE_PREFIX = 'oneconnect';
/** OneConnect 的设备没有房间的概念，先都记在这个房间 */
export const UNASSIGNED_ROOM: RoomId = 'unassigned';
/** 取设备上报的间隔 */
export const EVENT_POLL_MS = 2000;
/** 取设备列表的间隔；在线的设备也在这个时候上报一次状态 */
export const DEVICE_POLL_MS = 20000;
/** 一次查询最多等待的时间。查询的是本机的接口，不需要配置 */
export const REQUEST_TIMEOUT_MS = 5000;

const DEVICES_PATH = '/oneconnect/devices';
const EVENTS_PATH = '/oneconnect/events';
/** 通过 OneConnect 接入的设备目前都是摄像头 */
const DEVICE_TYPE = 'camera';

/** 转交的两种设备上报，以及各自的参数。参数在设备的上报里总是有的，所以都是必需的 */
const EVENTS: EventDef[] = [
  { name: 'personPassed', params: [{ name: 'eventId', type: 'string', required: true }, { name: 'timestamp', type: 'number', required: true }] },
  { name: 'wakeReported', params: [
    { name: 'wakeId', type: 'string', required: true },
    { name: 'score', type: 'number', required: true },
    { name: 'loudness', type: 'number', required: true },
    { name: 'timestamp', type: 'number', required: true },
  ] },
];

/** 应用给出的设备标识在这个中枢服务里的设备标识 */
export function deviceIdOf(udid: string): DeviceId {
  return `${DEVICE_PREFIX}.${udid}`;
}

function capabilityOf(deviceId: DeviceId): DeviceCapability {
  return { deviceId, properties: [], functionPoints: [], events: structuredClone(EVENTS) };
}

/** 上报中一个参数的值；类型与定义不符或者数值不是有限数时返回 undefined */
function paramValue(param: ParamDef, value: PropertyValue | undefined): PropertyValue | undefined {
  if (param.type === 'string') return typeof value === 'string' ? value : undefined;
  if (param.type === 'number') return typeof value === 'number' && Number.isFinite(value) ? value : undefined;
  return typeof value === 'boolean' ? value : undefined;
}

function isRecord(value: unknown): value is Record<string, unknown> {
  return typeof value === 'object' && value !== null && !Array.isArray(value);
}

/** 应答中的设备 */
interface AppDevice {
  udid: string;
  name: string;
  type: string;
  online: boolean;
}

/** 应答中的一条设备上报 */
interface AppReport {
  seq: number;
  type: string;
  udid: string;
  [param: string]: PropertyValue | undefined;
}

interface DevicesReply {
  running: boolean;
  devices: AppDevice[];
}

interface EventsReply {
  /** 设备上报编号的批次：应用重启后编号从 1 重新开始，批次也随之改变 */
  epoch: number;
  seq: number;
  events: AppReport[];
}

/** 检查设备的应答；有一台设备的字段不全时整份应答都按不符合格式处理，免得据它注销设备 */
function parseDevices(value: unknown): DevicesReply | undefined {
  if (!isRecord(value) || typeof value.running !== 'boolean' || !Array.isArray(value.devices)) return undefined;
  const devices: AppDevice[] = [];
  for (const item of value.devices) {
    if (!isRecord(item) || typeof item.udid !== 'string' || item.udid === '') return undefined;
    if (typeof item.name !== 'string' || typeof item.type !== 'string' || typeof item.online !== 'boolean') return undefined;
    devices.push({ udid: item.udid, name: item.name, type: item.type, online: item.online });
  }
  return { running: value.running, devices };
}

function parseEvents(value: unknown): EventsReply | undefined {
  if (!isRecord(value) || typeof value.epoch !== 'number' || typeof value.seq !== 'number' || !Array.isArray(value.events)) return undefined;
  const events: AppReport[] = [];
  for (const item of value.events) {
    if (!isRecord(item) || typeof item.seq !== 'number' || typeof item.type !== 'string' || typeof item.udid !== 'string') return undefined;
    events.push(item as AppReport);
  }
  return { epoch: value.epoch, seq: value.seq, events };
}

export class OneConnectAdapter implements DeviceAdapter {
  readonly id = DEVICE_PREFIX;
  readonly #url: string;
  readonly #log: Recorder;
  readonly #fetch: FetchLike | undefined;
  #ctx: AdapterContext | undefined;
  /** 停止时用来中止还在进行的查询 */
  #abort: AbortController | undefined;
  /** 启动和停止各换一个编号；查询返回时编号变了，说明这期间适配器停止过，这一轮的结果不再使用 */
  #run = 0;
  /** 应用当前的批次；还没有取到过设备上报时是 undefined */
  #epoch: number | undefined;
  /** 已经取到的最大序号 */
  #since = 0;
  /** 这个适配器名下、目前仍在的设备 */
  readonly #devices = new Set<DeviceId>();
  /** 是否已经把自己名下的设备与应用核对过一次 */
  #synced = false;
  /** 设备还没有登记、等设备列表更新之后再转交的上报 */
  readonly #held: AppReport[] = [];
  /** 取设备上报、取设备列表各自是否有一次正在进行 */
  #pollingEvents = false;
  #pollingDevices = false;
  /** 取设备列表正在进行时又收到了刷新它的请求：等这一次结束再刷新 */
  #refreshWanted = false;
  /** 上一次查询有没有成功；状态变化时才记日志 */
  #failing = false;
  #eventTimer: NodeJS.Timeout | undefined;
  #deviceTimer: NodeJS.Timeout | undefined;

  constructor(options: { url: string; log: Recorder; fetchImpl?: FetchLike }) {
    this.#url = options.url.replace(/\/+$/, '');
    this.#log = options.log;
    this.#fetch = options.fetchImpl;
  }

  /** 启动后立即各查询一次，但不等应用应答：应用可能还没有准备好，不能让启动停在这里 */
  async start(ctx: AdapterContext): Promise<void> {
    await this.stop();
    this.#ctx = ctx;
    this.#abort = new AbortController();
    this.#run += 1;
    this.#eventTimer = setInterval(() => this.#runPoll(() => this.#pollEvents()), EVENT_POLL_MS);
    this.#eventTimer.unref?.();
    this.#deviceTimer = setInterval(() => this.#runPoll(() => this.#pollDevices()), DEVICE_POLL_MS);
    this.#deviceTimer.unref?.();
    this.#runPoll(() => this.#pollDevices());
    this.#runPoll(() => this.#pollEvents());
  }

  async stop(): Promise<void> {
    this.#run += 1;
    if (this.#eventTimer !== undefined) clearInterval(this.#eventTimer);
    if (this.#deviceTimer !== undefined) clearInterval(this.#deviceTimer);
    this.#eventTimer = undefined;
    this.#deviceTimer = undefined;
    this.#abort?.abort();
    this.#abort = undefined;
    this.#ctx = undefined;
    this.#epoch = undefined;
    this.#since = 0;
    this.#devices.clear();
    this.#synced = false;
    this.#held.length = 0;
    this.#refreshWanted = false;
  }

  /** OneConnect 的设备没有可以设置的功能点，设备管理模块不会调用这个方法 */
  async send(): Promise<void> {
    throw new Error('OneConnect 的设备没有可以设置的功能点');
  }

  /** 定时查询的入口：查询意外出错时只记日志 */
  #runPoll(poll: () => Promise<void>): void {
    poll().catch((error: unknown) => {
      this.#log.error('向应用查询 OneConnect 设备时出错', { error: String((error as Error).message) });
    });
  }

  /** 查询返回时适配器是否已经停止：停止之后收到的结果不再使用 */
  #stopped(run: number): boolean {
    return run !== this.#run;
  }

  /** 向应用的本机接口发一个查询。应答可以使用时返回解析后的内容，否则返回 undefined */
  async #query<T>(path: string, parse: (value: unknown) => T | undefined, run: number): Promise<T | undefined> {
    const result = await httpRequest(`${this.#url}${path}`, { method: 'GET' }, REQUEST_TIMEOUT_MS, this.#fetch, this.#abort?.signal);
    let parsed: T | undefined;
    if (result.ok) {
      try {
        parsed = parse(JSON.parse(result.body));
      } catch {
        parsed = undefined;
      }
    }
    if (parsed !== undefined) {
      if (this.#failing) {
        this.#failing = false;
        this.#log.info('应用的本机接口恢复应答，继续取 OneConnect 的设备');
      }
      return parsed;
    }
    if (!this.#failing && !this.#stopped(run)) {
      this.#failing = true;
      this.#log.warn('向应用的本机接口查询 OneConnect 设备没有成功，下一轮再试', {
        path,
        status: result.status,
        reason: result.ok ? '应答的内容不符合格式' : result.reason ?? `HTTP ${result.status}`,
      });
    }
    return undefined;
  }

  /** 取设备列表，并按它更新登记的设备和在线状态 */
  async #pollDevices(): Promise<void> {
    if (this.#pollingDevices || this.#ctx === undefined) return;
    this.#pollingDevices = true;
    this.#refreshWanted = false;
    const run = this.#run;
    try {
      const reply = await this.#query(DEVICES_PATH, parseDevices, run);
      if (reply === undefined || this.#stopped(run) || !this.#ctx) return;
      // 应用里的设备管理没有启动：设备列表是空的，但这不表示设备被移除了，所以不改动已登记的设备
      if (!reply.running) return;
      const ctx = this.#ctx;
      if (!this.#synced) {
        // 上次运行时登记的设备先都当作还在：下面按应用里的列表核对，其中已经不在应用里的会被注销
        for (const meta of ctx.listDevices()) {
          if (meta.adapter === this.id) this.#devices.add(meta.deviceId);
        }
        this.#synced = true;
      }
      const present = new Set<DeviceId>();
      for (const device of reply.devices) {
        const deviceId = deviceIdOf(device.udid);
        present.add(deviceId);
        // 登记会把设备改成离线，所以每台设备只登记一次
        if (!this.#devices.has(deviceId)) {
          ctx.registerDevice({ deviceId, name: device.name, type: DEVICE_TYPE, room: UNASSIGNED_ROOM, adapter: this.id, online: false, registeredAt: Date.now(), lastSeenAt: 0 }, capabilityOf(deviceId));
          this.#devices.add(deviceId);
        }
        // 上报一次状态：离线的设备由此上线，在线的设备刷新最近一次消息的时间
        if (device.online) ctx.reportState(deviceId, {});
        else ctx.setOnline(deviceId, false);
      }
      const gone = [...this.#devices].filter((deviceId) => !present.has(deviceId));
      for (const deviceId of gone) {
        ctx.unregisterDevice(deviceId);
        this.#devices.delete(deviceId);
      }
      this.#deliverHeld(ctx);
    } finally {
      this.#pollingDevices = false;
      // 这次查询进行的时候收到过刷新设备列表的请求（有上报来自还没有登记的设备）：现在再刷新一次
      if (this.#refreshWanted) this.#refreshDevices();
    }
  }

  /** 请应用刷新设备列表后立即来取。已有一次取设备列表在进行时，等它结束再取 */
  #refreshDevices(): void {
    this.#refreshWanted = true;
    this.#runPoll(() => this.#pollDevices());
  }

  /** 取设备上报并转交 */
  async #pollEvents(): Promise<void> {
    if (this.#pollingEvents || this.#ctx === undefined) return;
    this.#pollingEvents = true;
    const run = this.#run;
    let refreshDevices = false;
    try {
      let reply = await this.#query(`${EVENTS_PATH}?since=${this.#since}`, parseEvents, run);
      if (reply === undefined || this.#stopped(run) || !this.#ctx) return;
      const epoch = this.#epoch;
      if (reply.epoch !== epoch) {
        this.#epoch = reply.epoch;
        if (epoch === undefined) {
          // 刚启动：只对齐到应用当前的序号，启动之前的上报不转交
          this.#since = reply.seq;
          return;
        }
        // 应用重启过，编号从 1 重新开始：刚才的应答是按旧的编号取的，从头再取一次
        reply = await this.#query(`${EVENTS_PATH}?since=0`, parseEvents, run);
        if (reply === undefined || this.#stopped(run) || !this.#ctx) return;
      } else if (reply.events.length > 0 && reply.events[0].seq > this.#since + 1) {
        // 应用只保留最近的设备上报，两次查询之间它丢掉了一部分
        this.#log.warn('有一些设备上报在取走之前就被应用丢掉了', { adapter: this.id, from: this.#since + 1, to: reply.events[0].seq - 1 });
      }
      this.#since = reply.seq;
      for (const report of reply.events) {
        if (!EVENTS.some((event) => event.name === report.type)) continue;
        const deviceId = deviceIdOf(report.udid);
        if (this.#devices.has(deviceId)) {
          this.#deliver(report, this.#ctx);
        } else {
          // 设备可能刚配对、设备列表还没有刷新，也可能已经被移除：先记下，刷新设备列表之后再说
          this.#held.push(report);
          refreshDevices = true;
        }
      }
    } finally {
      this.#pollingEvents = false;
    }
    if (refreshDevices) this.#refreshDevices();
  }

  /** 设备列表更新之后处理等着的上报：设备已经登记的转交，应用里已经没有的设备的不转交 */
  #deliverHeld(ctx: AdapterContext): void {
    if (this.#held.length === 0) return;
    const held = this.#held.splice(0);
    for (const report of held) {
      const deviceId = deviceIdOf(report.udid);
      if (this.#devices.has(deviceId)) this.#deliver(report, ctx);
      else this.#log.info('设备不在应用里，它的上报不转交', { deviceId, name: report.type });
    }
  }

  /** 转交一条设备上报 */
  #deliver(report: AppReport, ctx: AdapterContext): void {
    const definition = EVENTS.find((event) => event.name === report.type);
    if (!definition) return;
    const deviceId = deviceIdOf(report.udid);
    const params: Record<string, PropertyValue> = {};
    for (const param of definition.params) {
      const value = paramValue(param, report[param.name]);
      if (value === undefined) {
        this.#log.warn('设备上报的事件缺少必需的参数，或者参数的类型不对，已忽略', { deviceId, name: definition.name, param: param.name });
        return;
      }
      params[param.name] = value;
    }
    ctx.reportEvent(deviceId, definition.name, params);
    this.#log.info('转交设备上报的事件', { deviceId, name: definition.name, params });
  }
}
