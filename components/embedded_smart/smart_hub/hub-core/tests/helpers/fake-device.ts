// 测试用的假设备模块：实现 DSL 执行器和静态检查需要的接口，行为由测试直接控制。
import type { PropertyValue } from '../../src/common/types.ts';
import type { ControlResult, DeviceCapability, DeviceMeta, DeviceState, GroupMeta } from '../../src/device/types.ts';
import type { ExecutorDevice } from '../../src/dsl/executor.ts';

export interface DeviceSpec {
  deviceId: string;
  name?: string;
  room?: string;
  type?: string;
  properties: DeviceCapability['properties'];
  functionPoints?: DeviceCapability['functionPoints'];
  events?: DeviceCapability['events'];
  initial?: Record<string, PropertyValue>;
}

const meta = (spec: DeviceSpec): DeviceMeta => ({
  deviceId: spec.deviceId,
  name: spec.name ?? spec.deviceId,
  type: spec.type ?? 'light',
  room: spec.room ?? 'living',
  adapter: 'fake',
  online: true,
  registeredAt: 0,
  lastSeenAt: 0,
});

/** 一台假灯：开关和亮度 */
export const lamp = (deviceId: string, room = 'living', extra: Partial<DeviceSpec> = {}): DeviceSpec => ({
  deviceId,
  room,
  properties: [
    { name: 'switch', type: 'boolean' },
    { name: 'brightness', type: 'number', unit: '%', min: 0, max: 100 },
  ],
  functionPoints: [
    { name: 'switch', type: 'boolean', reversible: true, intrusion: 'passive', privacy: false },
    { name: 'brightness', type: 'number', min: 0, max: 100, reversible: true, intrusion: 'passive', privacy: false },
  ],
  events: [],
  ...extra,
});

export class FakeDevice implements ExecutorDevice {
  readonly specs = new Map<string, DeviceSpec>();
  readonly groups = new Map<string, GroupMeta>();
  readonly metas = new Map<string, DeviceMeta>();
  readonly capabilities = new Map<string, DeviceCapability>();
  readonly values = new Map<string, Record<string, PropertyValue>>();
  readonly online = new Set<string>();
  /** control 被调用的记录 */
  readonly calls: { deviceId: string; set: Record<string, PropertyValue>; at: number }[] = [];
  /** 这些设备的 control 会一直不返回 */
  readonly stuck = new Set<string>();
  /** control 的自定义行为；返回 undefined 表示按默认处理 */
  onControl: ((deviceId: string, set: Record<string, PropertyValue>) => ControlResult | undefined | Promise<ControlResult | undefined>) | undefined;

  add(spec: DeviceSpec): this {
    this.specs.set(spec.deviceId, spec);
    this.capabilities.set(spec.deviceId, { deviceId: spec.deviceId, properties: spec.properties, functionPoints: spec.functionPoints ?? [], events: spec.events ?? [] });
    this.online.add(spec.deviceId);
    const values: Record<string, PropertyValue> = {};
    for (const property of spec.properties) values[property.name] = spec.initial?.[property.name] ?? (property.type === 'boolean' ? false : property.type === 'number' ? (property.min ?? 0) : (property.values?.[0] ?? ''));
    this.values.set(spec.deviceId, values);
    return this;
  }

  addGroup(groupId: string, deviceIds: string[], room = 'living'): this {
    this.groups.set(groupId, { groupId, name: groupId, room, deviceIds });
    return this;
  }

  /** 设置设备的实际状态，相当于设备上报了新状态 */
  setState(deviceId: string, values: Record<string, PropertyValue>): void {
    Object.assign(this.values.get(deviceId) ?? {}, values);
  }

  async control(command: { deviceId: string; set: Record<string, PropertyValue> }): Promise<ControlResult> {
    this.calls.push({ deviceId: command.deviceId, set: { ...command.set }, at: performance.now() });
    if (this.stuck.has(command.deviceId)) return new Promise<ControlResult>(() => undefined);
    if (!this.online.has(command.deviceId)) return { ok: false, code: 'offline' };
    const custom = await this.onControl?.(command.deviceId, command.set);
    if (custom) return custom;
    return { ok: true, code: 'sent' };
  }

  getState(deviceId: string): DeviceState | undefined {
    const values = this.values.get(deviceId);
    if (!values) return undefined;
    const now = Date.now();
    const state: DeviceState = { deviceId, values: {}, updatedAt: now };
    for (const [name, value] of Object.entries(values)) state.values[name] = { value, since: now, updatedAt: now };
    return state;
  }

  getDevice(deviceId: string): DeviceMeta | undefined {
    const spec = this.specs.get(deviceId);
    return spec ? { ...meta(spec), online: this.online.has(deviceId) } : undefined;
  }

  getGroup(groupId: string): GroupMeta | undefined {
    return this.groups.get(groupId) ?? this.groups.get(`group.${groupId}`);
  }

  getCapability(deviceId: string): DeviceCapability | undefined {
    return this.capabilities.get(deviceId);
  }

  listDevices(): DeviceMeta[] {
    return [...this.specs.values()].map((spec) => ({ ...meta(spec), online: this.online.has(spec.deviceId) }));
  }
}
