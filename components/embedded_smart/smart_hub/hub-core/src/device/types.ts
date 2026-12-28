// 端侧设备管理模块的数据结构（03 §2）。
import type { DeviceId, PropertyValue, RoomId } from '../common/types.ts';

/** 设备元信息 */
export interface DeviceMeta {
  deviceId: DeviceId; // 设备标识，全屋唯一
  name: string; // 名称，如“书房台灯”
  type: string; // 设备类型：light、ac、curtain、lock、radar、camera、sensor、appliance
  room: RoomId; // 所在房间
  adapter: string; // 所属适配器的标识
  online: boolean;
  registeredAt: number; // 登记时间
  lastSeenAt: number; // 最近一次收到设备消息的时间
}

/** 设备组 */
export interface GroupMeta {
  groupId: string; // 组标识，全屋唯一
  name: string; // 名称，如“厨房灯组”
  room: RoomId;
  deviceIds: DeviceId[]; // 组内的设备
}

export type ValueType = 'boolean' | 'number' | 'string';

/** 可读取的属性 */
export interface PropertyDef {
  name: string; // 属性名，如 power、brightness、illuminance
  type: ValueType;
  unit?: string; // 计量单位，如 %、lux
  min?: number;
  max?: number;
  values?: string[]; // type 为 string 时的可取值
  signal?: string; // 该属性对应的房间级信号名，如 presence、illuminance、pm25。没有对应信号时不填
}

/** 可设置的功能点 */
export interface FunctionPointDef {
  name: string; // 功能点名，同时必须是该设备的一个属性名
  type: ValueType;
  min?: number;
  max?: number;
  values?: string[]; // type 为 string 时的可取值
  reversible: boolean; // 设置后能否恢复原状。开锁、关阀、断电这类为 false
  intrusion: 'none' | 'passive' | 'physical'; // physical 表示会改变现场，如设备移动、开关动作
  privacy: boolean; // 开启后是否会采集图像或声音，如摄像头、麦克风
}

/** 事件参数的定义 */
export interface ParamDef {
  name: string;
  type: ValueType;
  required: boolean;
}

/** 设备主动上报的事件 */
export interface EventDef {
  name: string; // 事件名，如 smokeAlarm、fallDetected
  params: ParamDef[];
}

/** 设备能力 */
export interface DeviceCapability {
  deviceId: DeviceId;
  properties: PropertyDef[]; // 可读取的属性
  functionPoints: FunctionPointDef[]; // 可设置的功能点
  events: EventDef[]; // 设备主动上报的事件
}

export interface StateValue {
  value: PropertyValue;
  since: number; // 该值开始的时间
  updatedAt: number; // 最近一次上报该值的时间
}

/** 设备状态：设备状态库中的一条 */
export interface DeviceState {
  deviceId: DeviceId;
  values: Record<string, StateValue>;
  updatedAt: number; // 最近一次状态上报的时间
}

/** 设备事件：设备状态发生变化时，端侧设备管理模块发出的通知 */
export interface DeviceEvent {
  id: string; // 事件编号
  kind: 'state' | 'event'; // state：属性发生变化；event：设备主动上报的事件
  deviceId: DeviceId;
  name: string; // 属性名或事件名
  value?: PropertyValue;
  prev?: PropertyValue; // kind 为 state 时的上一个值
  /** kind 为 event 时的事件参数 */
  params?: Record<string, PropertyValue>;
  origin: 'hub' | 'external'; // hub：由中枢下发的指令引起；external：其他原因
  ts: number;
}

/** 设置一台设备的功能点 */
export interface DeviceCommand {
  deviceId: DeviceId;
  set: Record<string, PropertyValue>;
}

export type ControlCode = 'sent' | 'offline' | 'unknown_device' | 'unknown_point' | 'bad_value' | 'adapter_error';

export interface ControlResult {
  ok: boolean; // 仅 code 为 sent 时为 true
  code: ControlCode;
}

/** 查询设备的过滤条件 */
export interface DeviceFilter {
  room?: RoomId;
  type?: string;
}
