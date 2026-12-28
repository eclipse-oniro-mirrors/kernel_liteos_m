// 设备信息和设备组的登记、保存和查询（03 §4.4）。
// 设备信息保存在数据目录下的 device/devices.json，内容为每台设备的元信息、能力和设备组。
// 登记或注销之后立即写回文件：先写临时文件，再改名覆盖原文件。
// 启动时读取这个文件，把其中的设备全部置为离线，等适配器上报后再置为在线。
import path from 'node:path';
import type { Recorder } from '../common/types.ts';
import { backupFile, loadJsonFile, saveJsonFile, type VersionedFile } from '../common/file-store.ts';
import type { DeviceCapability, DeviceFilter, DeviceMeta, FunctionPointDef, GroupMeta } from './types.ts';
import { LOG_KIND } from '../common/log.ts';

export const DEVICES_FILE = path.join('device', 'devices.json');

interface StoredDevice {
  meta: DeviceMeta;
  capability: DeviceCapability;
}

interface DeviceFile extends VersionedFile {
  devices: StoredDevice[];
  groups: GroupMeta[];
}

export class DeviceRegistry {
  readonly #file: string;
  readonly #log: Recorder;
  readonly #devices = new Map<string, StoredDevice>();
  readonly #groups = new Map<string, GroupMeta>();

  constructor(file: string, log: Recorder) {
    this.#file = file;
    this.#log = log;
  }

  /** 读取已登记的设备信息，全部置为离线。文件读不出来时备份原文件，按没有已登记设备处理 */
  load(): void {
    const outcome = loadJsonFile<DeviceFile>(this.#file);
    if (outcome.status !== 'ok') {
      if (outcome.status === 'corrupt') {
        this.#log.warn('设备信息文件无法读取，已备份原文件', { file: this.#file, reason: outcome.error });
        try {
          backupFile(this.#file);
        } catch (error) {
          this.#log.error('备份设备信息文件失败', { file: this.#file, error: String((error as Error).message) });
        }
      }
      return;
    }
    for (const item of Array.isArray(outcome.data.devices) ? outcome.data.devices : []) {
      if (!item || typeof item !== 'object' || !item.meta || typeof item.meta.deviceId !== 'string') continue;
      item.meta.online = false;
      this.#devices.set(item.meta.deviceId, { meta: item.meta, capability: normalizeCapability(item.capability, item.meta.deviceId) });
    }
    for (const group of Array.isArray(outcome.data.groups) ? outcome.data.groups : []) {
      if (group && typeof group.groupId === 'string' && Array.isArray(group.deviceIds)) this.#groups.set(group.groupId, group);
    }
  }

  /** 登记设备。新登记的设备先处于离线状态，等适配器上报在线 */
  registerDevice(meta: DeviceMeta, capability: DeviceCapability): void {
    const previous = this.#devices.get(meta.deviceId);
    const normalized = normalizeCapability({ ...capability, deviceId: meta.deviceId }, meta.deviceId);
    this.#devices.set(meta.deviceId, {
      meta: { ...meta, online: false, registeredAt: previous?.meta.registeredAt ?? meta.registeredAt, lastSeenAt: previous?.meta.lastSeenAt ?? 0 },
      capability: normalized,
    });
    if (!previous) this.#log.log(LOG_KIND.deviceRegistered, { deviceId: meta.deviceId, name: meta.name, type: meta.type, room: meta.room, adapter: meta.adapter });
    this.#save();
  }

  /** 注销设备：同时把它从各个设备组中去掉 */
  unregisterDevice(deviceId: string): void {
    if (!this.#devices.delete(deviceId)) return;
    for (const group of this.#groups.values()) {
      const index = group.deviceIds.indexOf(deviceId);
      if (index >= 0) group.deviceIds.splice(index, 1);
    }
    this.#save();
  }

  registerGroup(group: GroupMeta): void {
    this.#groups.set(group.groupId, { ...group, deviceIds: [...group.deviceIds] });
    this.#save();
  }

  /** 设置设备的在线状态。返回状态是否发生了变化 */
  setOnline(deviceId: string, online: boolean): boolean {
    const device = this.#devices.get(deviceId);
    if (!device || device.meta.online === online) return false;
    device.meta.online = online;
    return true;
  }

  /** 记下最近一次收到设备消息的时间 */
  touch(deviceId: string, now: number): void {
    const device = this.#devices.get(deviceId);
    if (device) device.meta.lastSeenAt = now;
  }

  /** 超过 offlineTimeoutMs 没有消息的在线设备置为离线。返回变为离线的设备标识 */
  markOffline(timeoutMs: number, now: number): string[] {
    const gone: string[] = [];
    for (const device of this.#devices.values()) {
      if (device.meta.online && now - device.meta.lastSeenAt > timeoutMs) {
        device.meta.online = false;
        gone.push(device.meta.deviceId);
      }
    }
    return gone;
  }

  getDevice(deviceId: string): DeviceMeta | undefined {
    return this.#devices.get(deviceId)?.meta;
  }

  getCapability(deviceId: string): DeviceCapability | undefined {
    return this.#devices.get(deviceId)?.capability;
  }

  /** 返回设备元信息数组。filter 可以按 room、type 过滤 */
  listDevices(filter?: DeviceFilter): DeviceMeta[] {
    const all = [...this.#devices.values()].map((item) => ({ ...item.meta }));
    if (!filter) return all;
    return all.filter((meta) => (filter.room === undefined || meta.room === filter.room) && (filter.type === undefined || meta.type === filter.type));
  }

  listGroups(): GroupMeta[] {
    return [...this.#groups.values()].map((group) => ({ ...group, deviceIds: [...group.deviceIds] }));
  }

  getGroup(groupId: string): GroupMeta | undefined {
    const group = this.#groups.get(groupId);
    return group ? { ...group, deviceIds: [...group.deviceIds] } : undefined;
  }

  #save(): void {
    try {
      saveJsonFile(this.#file, {
        formatVersion: 1,
        devices: [...this.#devices.values()].map((item) => ({ meta: { ...item.meta }, capability: item.capability })),
        groups: [...this.#groups.values()],
      });
    } catch (error) {
      this.#log.error('保存设备信息失败', { file: this.#file, error: String((error as Error).message) });
    }
  }
}

/** 功能点名必须同时是设备的一个属性名；不是的功能点不登记 */
export function normalizeCapability(capability: DeviceCapability, deviceId: string): DeviceCapability {
  const propertyNames = new Set((Array.isArray(capability.properties) ? capability.properties : []).map((item) => item.name));
  const functionPoints = (Array.isArray(capability.functionPoints) ? capability.functionPoints : []).filter((point: FunctionPointDef) => propertyNames.has(point.name));
  return {
    deviceId,
    properties: Array.isArray(capability.properties) ? capability.properties : [],
    functionPoints,
    events: Array.isArray(capability.events) ? capability.events : [],
  };
}
