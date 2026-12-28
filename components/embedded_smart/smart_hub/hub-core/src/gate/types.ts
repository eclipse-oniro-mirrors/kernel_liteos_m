// 统一仲裁模块的数据结构（06 §2）。
import type { ActionSource, Directive, MemberId, NotifyLevel, PropertyValue, Urgency } from '../common/types.ts';

/** 一个设备控制动作进入仲裁 */
export interface GateRequest {
  requestId: string; // 请求编号
  source: ActionSource; // 来源：Agent、预定时刻、主动服务引擎
  memberId?: MemberId; // 发起的成员。来源为 agent 时必填
  sceneId?: string; // 执行场景时的场景标识
  version?: number; // 场景版本，0 表示当前生效版本
  urgency: Urgency; // 紧急程度
  commands: { // 涉及的设备和功能点
    deviceId: string;
    points: string[]; // 功能点名
    /** 要设置的值。执行单个设备的设置时必须给出，执行场景时不需要 */
    set?: Record<string, PropertyValue>;
  }[];
  notify: NotifyLevel; // 告知方式
  irreversible: boolean; // 是否设置了不可逆的功能点
  touchesPrivacy: boolean; // 是否开启了摄像头或麦克风类的功能点
  evidence?: Record<string, { value: PropertyValue; ts: number }>; // 主动服务的触发依据
  confirmed: boolean; // 用户是否已确认
}

export type Decision = 'admit' | 'reject' | 'downgrade' | 'reschedule' | 'confirm_required';

export type Reason =
  | 'irreversible' // 动作不可逆
  | 'not_permitted' // 确认的成员没有权限
  | 'privacy' // 涉及摄像或麦克风
  | 'unknown_command' // 设备或功能点不存在
  | 'low_score' // 准入得分没有达到阈值
  | 'conflict_lower' // 与其他请求争用同一资源，得分较低
  | 'conflict_tie'; // 与其他请求争用同一资源，得分差距过小

/** 仲裁回执 */
export interface GateReceipt {
  requestId: string;
  decision: Decision;
  reason?: Reason;
  score?: number; // 准入得分
  notBefore?: number; // 决定为 reschedule 时，建议重新提交的最早时间
  directive?: Directive; // 决定为 admit 或 downgrade 时给出，已交给 DSL 执行引擎
}
