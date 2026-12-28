// 测试模拟器接口：本地接口中 /sim 开头的部分，供电脑上的 Web 测试模拟器调用。
// 读取：设备、设备能力、设备状态、设备组、情境表信号、规则信号，以及最近一段设备事件。
// 写入：模拟设备的状态变化、设备事件、在线或离线，以及直接写入或删除情境表中的信号。
// 设备状态变化经过模拟适配器的 setState 上报，与设备自己发生变化走同一条路径；直接写入信号的来源记为 simulator。
import type http from 'node:http';
import type { PropertyValue, SignalEntry } from '../common/types.ts';
import type { DeviceModule } from '../device/device-module.ts';
import type { DeviceEvent, EventDef, PropertyDef, ValueType } from '../device/types.ts';
import type { ProactiveModule } from '../proactive/proactive-module.ts';

export const SIM_BODY_LIMIT = 64 * 1024;
/** 保留的最近设备事件的条数 */
export const SIM_EVENT_LIMIT = 200;

export interface SimApiDeps {
  device: DeviceModule;
  proactive: ProactiveModule;
  version: string;
}

export interface SimDeviceSnapshot {
  deviceId: string;
  name: string;
  type: string;
  room: string;
  adapter: string;
  online: boolean;
  registeredAt: number;
  lastSeenAt: number;
  capability: { deviceId: string; properties: PropertyDef[]; functionPoints: unknown[]; events: EventDef[] };
  state: Record<string, { value: PropertyValue; since: number; updatedAt: number }>;
}

export interface SimStateSnapshot {
  ok: true;
  now: number;
  hub: { version: string };
  rooms: string[];
  devices: SimDeviceSnapshot[];
  groups: unknown[];
  signals: SignalEntry[];
  rules: { key: string; name: string; value: boolean; since: number; holdMs: number; all: unknown[] }[];
  events: DeviceEvent[];
}

function isPlainObject(value: unknown): value is Record<string, unknown> {
  return typeof value === 'object' && value !== null && !Array.isArray(value);
}

function valueMatchesType(type: ValueType, value: unknown): value is PropertyValue {
  switch (type) {
    case 'boolean':
      return typeof value === 'boolean';
    case 'number':
      return typeof value === 'number' && Number.isFinite(value);
    case 'string':
      return typeof value === 'string';
    default:
      return false;
  }
}

/** 值是否符合属性的定义：类型一致，数值在上下限之间，字符串在可取值之中 */
function matchesProperty(property: PropertyDef, value: unknown): value is PropertyValue {
  if (!valueMatchesType(property.type, value)) return false;
  if (property.type === 'number') {
    const number = value as number;
    if (property.min !== undefined && number < property.min) return false;
    if (property.max !== undefined && number > property.max) return false;
  }
  if (property.type === 'string' && property.values && !property.values.includes(value as string)) return false;
  return true;
}

function sendJson(res: http.ServerResponse, status: number, body: unknown): void {
  res.writeHead(status, { 'content-type': 'application/json; charset=utf-8' });
  res.end(JSON.stringify(body));
}

function fail(res: http.ServerResponse, status: number, code: string, message: string): void {
  sendJson(res, status, { ok: false, code, message });
}

function readBody(req: http.IncomingMessage, limit: number): Promise<Buffer | undefined> {
  return new Promise((resolve, reject) => {
    const chunks: Buffer[] = [];
    let size = 0;
    req.on('data', (chunk: Buffer) => {
      size += chunk.length;
      if (size > limit) {
        resolve(undefined);
        req.destroy();
        return;
      }
      chunks.push(chunk);
    });
    req.on('end', () => resolve(Buffer.concat(chunks)));
    req.on('error', reject);
  });
}

export class SimApi {
  readonly #deps: SimApiDeps;
  readonly #events: DeviceEvent[] = [];
  readonly #unsubscribe: () => void;

  constructor(deps: SimApiDeps) {
    this.#deps = deps;
    this.#unsubscribe = deps.device.onEvent((event) => {
      this.#events.push(event);
      if (this.#events.length > SIM_EVENT_LIMIT) this.#events.splice(0, this.#events.length - SIM_EVENT_LIMIT);
    });
  }

  /** 停止订阅设备事件 */
  stop(): void {
    this.#unsubscribe();
  }

  async handle(req: http.IncomingMessage, res: http.ServerResponse, pathname: string): Promise<void> {
    try {
      if (req.method === 'GET' && pathname === '/sim/state') {
        sendJson(res, 200, this.#snapshot());
        return;
      }
      if (req.method === 'POST' && pathname === '/sim/device/state') {
        const body = await this.#readJson(req, res);
        if (body) this.#setState(res, body);
        return;
      }
      if (req.method === 'POST' && pathname === '/sim/device/event') {
        const body = await this.#readJson(req, res);
        if (body) this.#emitEvent(res, body);
        return;
      }
      if (req.method === 'POST' && pathname === '/sim/device/online') {
        const body = await this.#readJson(req, res);
        if (body) this.#setOnline(res, body);
        return;
      }
      if (req.method === 'POST' && pathname === '/sim/signal') {
        const body = await this.#readJson(req, res);
        if (body) this.#writeSignal(res, body);
        return;
      }
      if (req.method === 'POST' && pathname === '/sim/signal/delete') {
        const body = await this.#readJson(req, res);
        if (body) this.#deleteSignal(res, body);
        return;
      }
      fail(res, 404, 'not_found', '接口不存在');
    } catch (error) {
      if (!res.headersSent) fail(res, 500, 'internal_error', String((error as Error).message));
      else res.end();
    }
  }

  #snapshot(): SimStateSnapshot {
    const { device, proactive, version } = this.#deps;
    const devices: SimDeviceSnapshot[] = device.listDevices().map((meta) => {
      const capability = device.getCapability(meta.deviceId);
      const state = device.getState(meta.deviceId);
      return {
        deviceId: meta.deviceId,
        name: meta.name,
        type: meta.type,
        room: meta.room,
        adapter: meta.adapter,
        online: meta.online,
        registeredAt: meta.registeredAt,
        lastSeenAt: meta.lastSeenAt,
        capability: {
          deviceId: meta.deviceId,
          properties: capability?.properties ?? [],
          functionPoints: capability?.functionPoints ?? [],
          events: capability?.events ?? [],
        },
        state: state?.values ?? {},
      };
    });
    const rooms: string[] = [];
    for (const item of devices) if (!rooms.includes(item.room)) rooms.push(item.room);
    const rules = proactive.engine.list().map((rule) => ({
      key: rule.key,
      name: rule.def.name,
      value: rule.value,
      since: rule.since,
      holdMs: rule.def.holdMs,
      all: rule.def.all,
    }));
    return {
      ok: true,
      now: Date.now(),
      hub: { version },
      rooms,
      devices,
      groups: device.listGroups(),
      signals: proactive.snapshot(),
      rules,
      events: [...this.#events],
    };
  }

  async #readJson(req: http.IncomingMessage, res: http.ServerResponse): Promise<Record<string, unknown> | undefined> {
    const body = await readBody(req, SIM_BODY_LIMIT);
    if (body === undefined) {
      fail(res, 413, 'body_too_large', '请求体过大');
      return undefined;
    }
    let raw: unknown;
    try {
      raw = body.length > 0 ? JSON.parse(body.toString('utf8')) : {};
    } catch {
      fail(res, 400, 'bad_json', '请求体不是合法的 JSON');
      return undefined;
    }
    if (!isPlainObject(raw)) {
      fail(res, 400, 'bad_json', '请求体必须是一个 JSON 对象');
      return undefined;
    }
    return raw;
  }

  /** 只接受属于模拟适配器的设备；返回设备标识，不通过时已写回响应并返回 undefined */
  #simulatedDevice(res: http.ServerResponse, deviceId: unknown): string | undefined {
    if (typeof deviceId !== 'string' || deviceId === '') {
      fail(res, 400, 'bad_request', '缺少 deviceId');
      return undefined;
    }
    const meta = this.#deps.device.getDevice(deviceId);
    if (!meta) {
      fail(res, 404, 'unknown_device', `没有这台设备：${deviceId}`);
      return undefined;
    }
    if (!meta.adapter || !this.#deps.device.simulated || meta.adapter !== this.#deps.device.simulated.id) {
      fail(res, 400, 'not_simulated', `设备 ${deviceId} 不属于模拟适配器`);
      return undefined;
    }
    return deviceId;
  }

  #setState(res: http.ServerResponse, body: Record<string, unknown>): void {
    const deviceId = this.#simulatedDevice(res, body.deviceId);
    if (!deviceId) return;
    const values = body.values;
    if (!isPlainObject(values) || Object.keys(values).length === 0) {
      fail(res, 400, 'bad_request', 'values 必须是非空对象');
      return;
    }
    const capability = this.#deps.device.getCapability(deviceId);
    const properties = new Map((capability?.properties ?? []).map((property) => [property.name, property]));
    const clean: Record<string, PropertyValue> = {};
    for (const [name, value] of Object.entries(values)) {
      const property = properties.get(name);
      if (!property) {
        fail(res, 400, 'unknown_property', `设备 ${deviceId} 没有属性 ${name}`);
        return;
      }
      if (!matchesProperty(property, value)) {
        fail(res, 400, 'bad_value', `属性 ${name} 的值不合法：${JSON.stringify(value)}`);
        return;
      }
      clean[name] = value;
    }
    this.#deps.device.simulated!.setState(deviceId, clean);
    sendJson(res, 200, { ok: true, deviceId, values: clean });
  }

  #emitEvent(res: http.ServerResponse, body: Record<string, unknown>): void {
    const deviceId = this.#simulatedDevice(res, body.deviceId);
    if (!deviceId) return;
    if (typeof body.name !== 'string' || body.name === '') {
      fail(res, 400, 'bad_request', '缺少事件名 name');
      return;
    }
    const name = body.name;
    const capability = this.#deps.device.getCapability(deviceId);
    const declared = capability?.events.find((event) => event.name === name);
    if (!declared) {
      fail(res, 400, 'unknown_event', `设备 ${deviceId} 没有声明事件 ${name}`);
      return;
    }
    const rawParams = body.params;
    if (rawParams !== undefined && !isPlainObject(rawParams)) {
      fail(res, 400, 'bad_params', 'params 必须是一个对象');
      return;
    }
    const params: Record<string, PropertyValue> = {};
    for (const def of declared.params) {
      const value = rawParams?.[def.name];
      if (value === undefined) {
        if (def.required) {
          fail(res, 400, 'bad_params', `缺少事件参数 ${def.name}`);
          return;
        }
        continue;
      }
      if (!valueMatchesType(def.type, value)) {
        fail(res, 400, 'bad_params', `事件参数 ${def.name} 的类型应为 ${def.type}`);
        return;
      }
      params[def.name] = value;
    }
    for (const key of Object.keys(rawParams ?? {})) {
      if (!declared.params.some((def) => def.name === key)) {
        fail(res, 400, 'bad_params', `事件 ${name} 没有参数 ${key}`);
        return;
      }
    }
    this.#deps.device.simulated!.emitEvent(deviceId, name, Object.keys(params).length > 0 ? params : undefined);
    sendJson(res, 200, { ok: true, deviceId, name, params });
  }

  #setOnline(res: http.ServerResponse, body: Record<string, unknown>): void {
    const deviceId = this.#simulatedDevice(res, body.deviceId);
    if (!deviceId) return;
    if (typeof body.online !== 'boolean') {
      fail(res, 400, 'bad_request', 'online 应为布尔值');
      return;
    }
    const device = this.#deps.device;
    if (body.online) {
      // 重新上报一次当前状态：设备置为在线，并刷新最近收到消息的时间
      const state = device.getState(deviceId);
      const values: Record<string, PropertyValue> = {};
      for (const [name, record] of Object.entries(state?.values ?? {})) values[name] = record.value;
      if (Object.keys(values).length > 0) device.simulated!.setState(deviceId, values);
      else device.setOnline(deviceId, true);
    } else {
      device.setOnline(deviceId, false);
    }
    sendJson(res, 200, { ok: true, deviceId, online: device.getDevice(deviceId)?.online ?? false });
  }

  #writeSignal(res: http.ServerResponse, body: Record<string, unknown>): void {
    if (typeof body.key !== 'string' || !/^[A-Za-z0-9_][A-Za-z0-9_.-]*$/.test(body.key)) {
      fail(res, 400, 'bad_key', '信号名不合法：应由字母、数字、下划线、点或短横线组成');
      return;
    }
    const value = body.value;
    if (!valueMatchesType('boolean', value) && !valueMatchesType('number', value) && !valueMatchesType('string', value)) {
      fail(res, 400, 'bad_value', '信号的值应为布尔值、数值或字符串');
      return;
    }
    let ttlMs: number | undefined;
    if (body.ttlMs !== undefined && body.ttlMs !== null) {
      if (typeof body.ttlMs !== 'number' || !Number.isFinite(body.ttlMs) || body.ttlMs <= 0) {
        fail(res, 400, 'bad_ttl', 'ttlMs 应为大于 0 的毫秒数');
        return;
      }
      ttlMs = body.ttlMs;
    }
    const outcome = this.#deps.proactive.writeSimulatedSignal(body.key, value, ttlMs);
    sendJson(res, 200, { ok: true, key: body.key, value, changed: outcome.changed, prev: outcome.prev });
  }

  #deleteSignal(res: http.ServerResponse, body: Record<string, unknown>): void {
    if (typeof body.key !== 'string' || body.key === '') {
      fail(res, 400, 'bad_key', '缺少信号名 key');
      return;
    }
    const existed = this.#deps.proactive.deleteSimulatedSignal(body.key);
    sendJson(res, 200, { ok: true, key: body.key, existed });
  }
}
