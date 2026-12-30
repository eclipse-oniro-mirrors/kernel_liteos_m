// 适配器的接口，以及适配器向模块上报数据的接口（03 §3.1）。
// 每种接入协议实现一个 DeviceAdapter；模拟适配器用于开发和测试。
import type { DeviceId, PropertyValue, RoomId } from '../common/types.ts';
import type { DeviceCapability, DeviceFilter, DeviceMeta, GroupMeta } from './types.ts';

export interface Frame {
  width: number;
  height: number;
  format: 'jpeg';
  data: Uint8Array;
}

export interface DeviceAdapter {
  readonly id: string; // 适配器标识
  start(ctx: AdapterContext): Promise<void>;
  stop(): Promise<void>;
  /** 把要设置的功能点翻译成该协议的设备指令并发送。发送失败时抛出异常 */
  send(deviceId: DeviceId, set: Record<string, PropertyValue>): Promise<void>;
  /** 取房间内一帧摄像头画面；房间内没有摄像头时返回 null */
  getFrame?(roomId: RoomId): Frame | null;
}

/** 适配器用它向模块上报数据 */
export interface AdapterContext {
  /** 已登记的设备，filter 可以按 room、type 过滤。适配器启动时用它核对自己名下的设备 */
  listDevices(filter?: DeviceFilter): DeviceMeta[];
  registerDevice(meta: DeviceMeta, capability: DeviceCapability): void;
  unregisterDevice(deviceId: DeviceId): void;
  registerGroup(group: GroupMeta): void;
  setOnline(deviceId: DeviceId, online: boolean): void;
  reportState(deviceId: DeviceId, values: Record<string, PropertyValue>): void;
  reportEvent(deviceId: DeviceId, name: string, params?: Record<string, PropertyValue>): void;
}
