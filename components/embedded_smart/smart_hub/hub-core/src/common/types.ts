// 各模块共用的类型（02 §4），以及几个模块之间传递的数据结构。

export type DeviceId = string; // 设备标识
export type RoomId = string; // 房间标识，如 study、living
export type MemberId = string; // 成员标识
export type PropertyValue = boolean | number | string; // 设备属性的值

export type MemberRole = 'OWNER' | 'ADMIN' | 'MEMBER' | 'SHARE'; // 成员角色
export type Urgency = 'safety' | 'comfort' | 'convenience'; // 紧急程度
export type NotifyLevel = 'none' | 'passive' | 'push' | 'voice'; // 告知方式：不告知、只体现在设备状态上、App 提示、语音播报

export type ActionSource = 'agent' | 'schedule' | 'proactive'; // 执行指令的来源：Agent、预定时刻、主动服务引擎

/** 一条日志 */
export interface LogRecord {
  t: number; // 记录时间
  kind: string; // 记录类型，见 02 §6.2
  module: string; // 产生记录的模块
  memberId?: MemberId; // 与某个成员有关的记录带上成员标识
  data: Record<string, unknown>; // 记录内容
}

/** 场景或规则信号没有通过静态检查时的一条错误 */
export interface CompileError {
  code: string; // 错误码，见 07 §4
  field: string; // 出错的字段
  message: string;
}

/** 执行一个场景（06 §3、07 §6.1） */
export interface SceneDirective {
  kind: 'scene';
  directiveId: string;
  sceneId: string;
  version: number; // 0 表示当前生效版本
  notifyOverride?: NotifyLevel; // 仲裁要求改变告知方式时给出
  requestId: string; // 仲裁请求的编号，回执按它对应
  source: ActionSource;
  memberId?: MemberId; // 发起请求的成员，执行记录带上它
}

/** 执行单个设备的设置 */
export interface DeviceDirective {
  kind: 'device';
  directiveId: string;
  deviceId: DeviceId;
  set: Record<string, PropertyValue>;
  requestId: string;
  source: ActionSource;
  memberId?: MemberId;
}

export type Directive = SceneDirective | DeviceDirective;

export type ReceiptStatus = 'succeeded' | 'partial' | 'failed';
export type ReceiptReason = 'scene_not_found' | 'scene_inactive' | 'gate_failed' | 'device_failed' | 'aborted' | 'timeout' | 'cancelled';

export interface ExecutionReceipt {
  directiveId: string;
  requestId: string;
  status: ReceiptStatus;
  reason?: ReceiptReason;
  failures: { deviceId: DeviceId; point: string; code: string }[];
  startedAt: number;
  finishedAt: number;
}

/** 信号的上下文：空间、人员、设备和数据详情。中枢知道多少填多少，不参与信号名和谓词（04 §2.1） */
export interface SignalContext {
  room?: RoomId; // 空间
  memberId?: MemberId; // 人员：来自能识别出成员的身份来源（对话入口），不知道时不填
  deviceId?: DeviceId; // 设备：设备信号、设备事件有；房间级汇总量没有
  params?: Record<string, PropertyValue>; // 数据详情：设备事件的参数等
}

/** 情境表中的一行（04 §2.1） */
export interface SignalEntry {
  key: string; // 信号名
  value: PropertyValue;
  source: 'device' | 'perception' | 'rule' | 'clock' | 'profile' | 'identity' | 'simulator';
  since: number; // 该值开始的时间
  updatedAt: number; // 最近一次确认该值的时间
  confidence: number; // 0 到 1
  ttl: number; // 有效期，毫秒；Infinity 表示不限
  origin?: { deviceId: DeviceId; property: string }; // 来源为 device 时，记录取自哪台设备的哪个属性
  context?: SignalContext; // 这条信号的上下文
}

/** 读取情境的方式：按信号名，或按前缀 */
export interface SituationQuery {
  keys?: string[];
  prefix?: string;
}

export type SituationReader = (query: SituationQuery) => SignalEntry[];

/** 发 HTTP 请求的函数，与全局的 fetch 用法相同；测试时可以替换 */
export type FetchLike = (input: string | URL, init?: { method?: string; headers?: Record<string, string>; body?: string; signal?: AbortSignal }) => Promise<{
  ok: boolean;
  status: number;
  text(): Promise<string>;
}>;

/** DSL 执行引擎登记给主动服务引擎的触发方式（07 §5.3） */
export interface TriggerRegistration {
  sceneId: string;
  version: number;
  urgency: Urgency;
  segment: string; // 触发所用的规则信号
  phase: 'enter' | 'exit';
  cooldownMs: number; // 两次触发之间的最小间隔
}

/** 通用的时间与日志记录接口，各模块通过它写日志 */
export interface Recorder {
  /** module 字段的取值 */
  readonly module: string;
  /** 写一条日志 */
  log(kind: string, data?: Record<string, unknown>, memberId?: string): void;
  info(message: string, data?: Record<string, unknown>): void;
  warn(message: string, data?: Record<string, unknown>): void;
  error(message: string, data?: Record<string, unknown>): void;
}
