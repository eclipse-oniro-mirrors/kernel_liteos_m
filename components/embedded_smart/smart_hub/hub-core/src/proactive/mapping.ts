// 设备事件到信号的写入规则（04 §2.2）。
//   属性变化，属性带有 signal，并且 signal 是 presence      → 写入 room.<房间>.presence：房间内只要有一台设备的 presence 为 true，值就是“有人”
//   属性变化，属性带有其他 signal                          → 写入 room.<房间>.<signal>，值为属性的值
//   属性变化                                               → 写入 device.<设备标识>.<属性名>
//   属性变化，设备可以设置，并且变化的来源是 external         → 写入一条 manual_operation 日志
//   设备上报的事件                                         → 写入 device.<设备标识>.<事件名>，值为 true，事件参数放进 context
import type { PropertyValue, Recorder } from '../common/types.ts';
import { LOG_KIND } from '../common/log.ts';
import type { DeviceCapability, DeviceEvent, DeviceMeta, PropertyDef, StateValue } from '../device/types.ts';
import type { SituationTable } from './signals.ts';

export const PRESENCE_SIGNAL = 'presence';
export const PRESENT = '有人';
export const ABSENT = '无人';
/** 设备事件的有效期 */
export const EVENT_SIGNAL_TTL = 60 * 1000;
/** 来源是设备的信号的有效期 */
export const DEVICE_SIGNAL_TTL = 10 * 60 * 1000;

export interface MappingDeps {
  table: SituationTable;
  log: Recorder;
  getDevice(deviceId: string): DeviceMeta | undefined;
  getCapability(deviceId: string): DeviceCapability | undefined;
  /** 设备状态库中某个属性的当前记录 */
  getPropertyValue(deviceId: string, property: string): StateValue | undefined;
  /** 房间内是否有设备的 presence 为 true */
  roomHasPresence(room: string): boolean;
}

export function deviceSignalKey(deviceId: string, property: string): string {
  return `device.${deviceId}.${property}`;
}

/** 房间级信号：room.<房间>.<量>，如 room.study.presence、room.study.illuminance、room.study.activity */
export function roomSignalKey(room: string, signal: string): string {
  return `room.${room}.${signal}`;
}

/** 某个房间的房间级信号，如 room.study.presence、room.study.illuminance、room.study.activity */
export function roomSignals(table: SituationTable, room: string): Record<string, PropertyValue> {
  const out: Record<string, PropertyValue> = {};
  const prefix = `room.${room}.`;
  for (const entry of table.snapshot()) {
    if (entry.key.startsWith(prefix)) out[entry.key] = entry.value;
  }
  return out;
}

/** 按写入规则处理一个设备事件 */
export function applyDeviceEvent(event: DeviceEvent, deps: MappingDeps): void {
  if (event.kind === 'event') {
    // 设备上报的事件：值为 true，有效期 60 秒；事件参数放进 context
    const meta = deps.getDevice(event.deviceId);
    deps.table.set(deviceSignalKey(event.deviceId, event.name), true, {
      source: 'device',
      ttl: EVENT_SIGNAL_TTL,
      now: event.ts,
      context: { ...(meta ? { room: meta.room } : {}), deviceId: event.deviceId, ...(event.params ? { params: { ...event.params } } : {}) },
    });
    return;
  }
  const meta = deps.getDevice(event.deviceId);
  const capability = deps.getCapability(event.deviceId);
  if (!meta || !capability) return;
  const property = capability.properties.find((item) => item.name === event.name);
  if (!property) return;
  const record = deps.getPropertyValue(event.deviceId, event.name);
  writeProperty(deps, meta, property, event.value as PropertyValue, record?.since ?? event.ts, record?.updatedAt ?? event.ts);

  // 设备可以设置，并且变化的来源是 external：记下这次人工操作
  if (event.origin === 'external' && capability.functionPoints.length > 0) {
    deps.log.log(LOG_KIND.manualOperation, {
      deviceId: event.deviceId,
      property: event.name,
      prev: event.prev,
      value: event.value,
      room: meta.room,
      situation: roomSignals(deps.table, meta.room),
    });
  }
}

/** 把设备的一个属性写入情境表：房间级信号（属性带有 signal 时）和设备信号 */
export function writeProperty(deps: Pick<MappingDeps, 'table' | 'roomHasPresence'>, meta: DeviceMeta, property: PropertyDef, value: PropertyValue, since: number, updatedAt: number): void {
  const origin = { deviceId: meta.deviceId, property: property.name };
  const base = { source: 'device' as const, ttl: DEVICE_SIGNAL_TTL, origin, since, now: updatedAt };
  if (property.signal === PRESENCE_SIGNAL) {
    deps.table.set(roomSignalKey(meta.room, PRESENCE_SIGNAL), deps.roomHasPresence(meta.room) ? PRESENT : ABSENT, { ...base, context: { room: meta.room } });
  } else if (property.signal) {
    deps.table.set(roomSignalKey(meta.room, property.signal), value, { ...base, context: { room: meta.room } });
  }
  deps.table.set(deviceSignalKey(meta.deviceId, property.name), value, { ...base, context: { room: meta.room, deviceId: meta.deviceId } });
}
