// 安全检查（06 §4.1）：不可逆的功能点、涉及摄像或麦克风的功能点、设备或功能点是否存在。
import type { SituationReader } from '../common/types.ts';
import type { MemberRegistry } from '../common/members.ts';
import type { DeviceCapability } from '../device/types.ts';
import type { GateRequest, Reason } from './types.ts';

export interface SafetyDeps {
  getCapability(deviceId: string): DeviceCapability | undefined;
  members: MemberRegistry;
  /** 读取情境的函数；没有设置时按家中没有成员处理 */
  situation: () => SituationReader | undefined;
}

export type SafetyOutcome =
  | { ok: true; irreversible: boolean; touchesPrivacy: boolean }
  | { ok: false; decision: 'reject' | 'confirm_required'; reason: Reason };

/** 按设备能力计算请求的两个标记，并检查设备和功能点是否存在 */
export function analyzeCommands(commands: GateRequest['commands'], getCapability: (deviceId: string) => DeviceCapability | undefined): { exists: boolean; irreversible: boolean; touchesPrivacy: boolean } {
  let exists = commands.length > 0;
  let irreversible = false;
  let touchesPrivacy = false;
  for (const command of commands) {
    const capability = getCapability(command.deviceId);
    if (!capability || command.points.length === 0) {
      exists = false;
      continue;
    }
    for (const pointName of command.points) {
      const point = capability.functionPoints.find((item) => item.name === pointName);
      if (!point) {
        exists = false;
        continue;
      }
      if (!point.reversible) irreversible = true;
      if (point.privacy) touchesPrivacy = true;
    }
  }
  return { exists, irreversible, touchesPrivacy };
}

/** 确认的成员是否有权确认不可逆的动作：只有 OWNER 和 ADMIN 可以 */
export function canConfirmIrreversible(members: MemberRegistry, memberId: string | undefined): boolean {
  const role = members.getMember(memberId ?? '')?.role;
  return role === 'OWNER' || role === 'ADMIN';
}

/** 家中当前有哪些成员：情境表中有 member.<成员标识>.room 的成员 */
export function membersAtHome(read: SituationReader | undefined): string[] {
  if (!read) return [];
  return read({ prefix: 'member.' })
    .filter((entry) => typeof entry.value === 'string' && entry.value !== '')
    .map((entry) => entry.key.slice('member.'.length, -'.room'.length));
}

/** 安全检查。按设备或功能点是否存在、不可逆、涉及摄像或麦克风的顺序进行，前一项不通过时不再进行后面的检查 */
export function checkSafety(request: GateRequest, deps: SafetyDeps): SafetyOutcome {
  const analyzed = analyzeCommands(request.commands, deps.getCapability);
  if (!analyzed.exists) return { ok: false, decision: 'reject', reason: 'unknown_command' };

  if (analyzed.irreversible) {
    if (request.source !== 'agent') return { ok: false, decision: 'reject', reason: 'irreversible' };
    if (!request.confirmed) return { ok: false, decision: 'confirm_required', reason: 'irreversible' };
    if (!canConfirmIrreversible(deps.members, request.memberId)) return { ok: false, decision: 'reject', reason: 'not_permitted' };
  }

  // 主动服务引擎或预定时刻要开启摄像头或麦克风，而家中有角色不是 OWNER 的成员时拒绝
  if (analyzed.touchesPrivacy && request.source !== 'agent') {
    const others = membersAtHome(deps.situation()).filter((memberId) => deps.members.getMember(memberId)?.role !== 'OWNER');
    if (others.length > 0) return { ok: false, decision: 'reject', reason: 'privacy' };
  }
  return { ok: true, irreversible: analyzed.irreversible, touchesPrivacy: analyzed.touchesPrivacy };
}
