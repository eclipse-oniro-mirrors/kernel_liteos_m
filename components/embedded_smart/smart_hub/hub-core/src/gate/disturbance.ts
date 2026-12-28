// 准入打分（06 §4.2）：得分 = U × R × W ÷ (C × D)。
//   U 紧急程度：safety 100，comfort 10，convenience 1
//   R 可逆性：通过安全检查的请求都是可逆的，取 1
//   W 成员角色：OWNER 4，ADMIN 3，MEMBER 2，SHARE 1
//   C 受影响的人对打扰的敏感程度：睡眠 10，家中有婴儿或需要照护的病人 10，办公 5，清醒且空闲 1
//   D 打扰成本：intrusion 为 physical 的功能点取 10，其他取 1；voice 取 5，push 取 3，none 和 passive 取 1。取两者中较大的一个
import type { NotifyLevel, SituationReader, Urgency } from '../common/types.ts';
import type { MemberRegistry } from '../common/members.ts';
import type { DeviceCapability, DeviceMeta } from '../device/types.ts';
import type { GateRequest, Reason } from './types.ts';

const URGENCY_U: Record<Urgency, number> = { safety: 100, comfort: 10, convenience: 1 };
const NOTIFY_D: Record<NotifyLevel, number> = { voice: 5, push: 3, passive: 1, none: 1 };

/** 告知方式的降级顺序：voice 降为 push，push 降为 passive。passive 和 none 不能再降 */
export function downgradeNotify(level: NotifyLevel): NotifyLevel | undefined {
  if (level === 'voice') return 'push';
  if (level === 'push') return 'passive';
  return undefined;
}

export interface DisturbanceDeps {
  getCapability(deviceId: string): DeviceCapability | undefined;
  getDevice(deviceId: string): DeviceMeta | undefined;
  members: MemberRegistry;
  isVulnerable(): boolean;
}

export interface ScoreBreakdown {
  score: number;
  U: number;
  W: number;
  C: number;
  D: number;
  /** 受影响的房间：请求中各台设备所在的房间 */
  rooms: string[];
  /** 受影响的房间里是否有房间有人 */
  occupied: boolean;
}

/** 成员角色的权重 W 的取法 */
export function roleWeightFor(request: GateRequest, rooms: string[], members: MemberRegistry, read: SituationReader | undefined): number {
  // Agent：发起成员的角色权重。成员不存在时取 1
  if (request.source === 'agent') {
    const role = members.getMember(request.memberId ?? '')?.role;
    return role ? members.getRoleWeight(role) : 1;
  }
  // 受影响房间内成员的最大角色权重；这些房间里没有已识别的成员时，取所有成员中最大的角色权重
  if (request.source === 'proactive' && read && rooms.length > 0) {
    const inside = read({ prefix: 'member.' }).filter((entry) => typeof entry.value === 'string' && rooms.includes(entry.value));
    const weights = inside.map((entry) => members.getMember(entry.key.slice('member.'.length, -'.room'.length))?.role).filter((role) => role !== undefined);
    if (weights.length > 0) return Math.max(...weights.map((role) => members.getRoleWeight(role!)));
  }
  return members.maxRoleWeight();
}

/** 单个房间的敏感程度：不是“有人”取 0；睡眠取 10；家中有婴儿或需要照护的病人取 10；办公取 5；其他有人在家的情况取 1 */
export function roomSensitivity(room: string, read: SituationReader | undefined, vulnerable: boolean): number {
  const presence = read?.({ keys: [`room.${room}.presence`] })[0];
  if (!presence || presence.value !== '有人') return 0;
  const activity = read?.({ keys: [`room.${room}.activity`] })[0]?.value;
  if (activity === '睡眠') return 10;
  if (vulnerable) return 10;
  if (activity === '办公') return 5;
  return 1;
}

export function computeScore(request: GateRequest, rooms: string[], notify: NotifyLevel, deps: DisturbanceDeps, read: SituationReader | undefined, forceQuiet = false): ScoreBreakdown {
  const U = URGENCY_U[request.urgency];
  const W = roleWeightFor(request, rooms, deps.members, read);
  // forceQuiet：按 C 取 1、D 取 1 计算，用于没有做准入打分的请求在冲突仲裁中的比较
  const C = forceQuiet ? 1 : rooms.length === 0 ? 0 : Math.max(...rooms.map((room) => roomSensitivity(room, read, deps.isVulnerable())));
  let pointFactor = 1;
  for (const command of request.commands) {
    const capability = deps.getCapability(command.deviceId);
    if (command.points.some((point) => capability?.functionPoints.find((item) => item.name === point)?.intrusion === 'physical')) pointFactor = 10;
  }
  const D = forceQuiet ? 1 : Math.max(pointFactor, NOTIFY_D[notify]);
  const score = (U * 1 * W) / (Math.max(C, 1) * D);
  return { score, U, W, C, D, rooms, occupied: C > 0 };
}

export type AdmissionOutcome =
  | { kind: 'pass'; score: number; notifyOverride?: undefined }
  | { kind: 'downgrade'; score: number; notifyOverride: NotifyLevel }
  | { kind: 'confirm_required' | 'reschedule' | 'reject'; reason: Reason; notBefore?: number; score: number };

/** 准入打分的判定。threshold 是放行阈值，now 是当前时间 */
export function evaluateAdmission(request: GateRequest, deps: DisturbanceDeps, read: SituationReader | undefined, threshold: number, now: number): AdmissionOutcome {
  const rooms = new Set<string>();
  for (const command of request.commands) {
    const room = deps.getDevice(command.deviceId)?.room;
    if (room) rooms.add(room);
  }
  const roomList = [...rooms];
  // 用户已确认，或受影响的房间内全部无人：不做准入打分
  const quiet = request.confirmed || roomList.every((room) => roomSensitivity(room, read, deps.isVulnerable()) === 0);
  if (quiet) {
    return { kind: 'pass', score: computeScore(request, roomList, request.notify, deps, read, true).score };
  }
  const first = computeScore(request, roomList, request.notify, deps, read);
  if (first.score >= threshold) return { kind: 'pass', score: first.score };

  const lower = downgradeNotify(request.notify);
  if (lower) {
    const second = computeScore(request, roomList, lower, deps, read);
    if (second.score >= threshold) return { kind: 'downgrade', score: second.score, notifyOverride: lower };
  }
  const failed = lower ? computeScore(request, roomList, lower, deps, read).score : first.score;
  if (request.source === 'agent') return { kind: 'confirm_required', reason: 'low_score', score: failed };
  if (request.source === 'proactive') return { kind: 'reschedule', reason: 'low_score', score: failed, notBefore: now + 10 * 60 * 1000 };
  return { kind: 'reject', reason: 'low_score', score: failed };
}
