// 把设备控制操作转换成仲裁请求，并把仲裁回执和执行回执转换成文字（05 §5）。
import type { ExecutionReceipt, PropertyValue, ReceiptReason } from '../common/types.ts';
import type { DeviceCapability } from '../device/types.ts';
import type { GateReceipt, GateRequest } from '../gate/types.ts';

/** 工具返回给 Agent 的内容 */
export interface ToolOutcome {
  ok: boolean;
  code?: string;
  message: string;
  [extra: string]: unknown;
}

/** 一次设备控制或场景执行的最终结果在收到回执后保存多久 */
export const RESULT_RETENTION_MS = 24 * 60 * 60 * 1000;
/** 最多保存多少条执行结果，超过时删除最早的 */
const RESULT_LIMIT = 2000;

export interface ActionResult {
  requestId: string;
  status: 'running' | 'done';
  receipt?: ExecutionReceipt;
  at: number;
}

/** 执行结果的保存：供 Agent 用 getActionResult 查询。中枢服务重启后，之前的结果查不到 */
export class ActionResultStore {
  readonly #items = new Map<string, ActionResult>();

  mark(requestId: string, now = Date.now()): void {
    this.#items.set(requestId, { requestId, status: 'running', at: now });
    this.#purge(now);
  }

  complete(receipt: ExecutionReceipt, now = Date.now()): void {
    this.#items.set(receipt.requestId, { requestId: receipt.requestId, status: 'done', receipt, at: now });
  }

  lookup(requestId: string, now = Date.now()): ActionResult | undefined {
    const item = this.#items.get(requestId);
    if (!item) return undefined;
    return now - item.at > RESULT_RETENTION_MS ? undefined : item;
  }

  #purge(now: number): void {
    if (this.#items.size <= RESULT_LIMIT) return;
    const ordered = [...this.#items.values()].sort((a, b) => a.at - b.at);
    for (const item of ordered.slice(0, ordered.length - RESULT_LIMIT)) this.#items.delete(item.requestId);
    for (const [key, item] of this.#items) {
      if (now - item.at > RESULT_RETENTION_MS) this.#items.delete(key);
    }
  }

  clear(): void {
    this.#items.clear();
  }
}

const REASON_TEXT: Record<ReceiptReason, string> = {
  scene_not_found: '场景不存在',
  scene_inactive: '场景尚未生效',
  gate_failed: '前置条件不满足，没有执行',
  device_failed: '有设备没有设置成功',
  aborted: '中途停止',
  timeout: '执行超时',
  cancelled: '被取消',
};

export const CODE_TEXT: Record<string, string> = {
  offline: '设备离线',
  unknown_device: '设备不存在',
  unknown_point: '功能点不存在',
  bad_value: '值不合法',
  adapter_error: '下发失败',
  not_effective: '设置没有生效',
};

/** 执行回执的文字说明（05 §5.3） */
export function describeExecution(receipt: ExecutionReceipt, deviceName: (deviceId: string) => string): string {
  if (receipt.status === 'succeeded') return '已执行';
  if (receipt.status === 'partial') {
    const parts = receipt.failures.map((failure) => `${deviceName(failure.deviceId)}（${failure.point}）：${CODE_TEXT[failure.code] ?? failure.code}`);
    return `已执行，以下设备没有成功：${parts.join('；')}`;
  }
  if (receipt.reason === 'gate_failed') return REASON_TEXT.gate_failed;
  return `没有执行：${receipt.reason ? REASON_TEXT[receipt.reason] : '没有执行到任何设备'}`;
}

/** 需要用户处理或没有执行时，返回给 Agent 的原因；执行了时返回 undefined */
export function explainGateReceipt(receipt: GateReceipt): { message: string; needsUser: boolean } | undefined {
  if (receipt.decision === 'admit' || receipt.decision === 'downgrade') return undefined;
  switch (`${receipt.decision}/${receipt.reason ?? ''}`) {
    case 'confirm_required/irreversible':
      return { message: '这个动作不可逆，需要所有者或管理员确认', needsUser: true };
    case 'confirm_required/low_score':
      return { message: '这个动作可能打扰到人，需要用户确认', needsUser: true };
    case 'reject/not_permitted':
      return { message: '确认的成员没有权限，需要所有者或管理员确认', needsUser: true };
    case 'reject/conflict_tie':
      return { message: '与另一个请求冲突，需要用户决定', needsUser: true };
    case 'reject/conflict_lower':
      return { message: '另一个优先级更高的请求正在执行', needsUser: false };
    case 'reject/irreversible':
      return { message: '不能执行：这个动作不可逆，只能由用户确认后执行', needsUser: false };
    case 'reject/privacy':
      return { message: '不能执行：这个动作会开启摄像头或麦克风', needsUser: false };
    case 'reject/unknown_command':
      return { message: '不能执行：设备或功能点不存在', needsUser: false };
    default:
      return { message: `不能执行：${receipt.reason ?? receipt.decision}`, needsUser: false };
  }
}

/** 按设备能力计算请求的两个标记 */
export function flagsForCommands(commands: { deviceId: string; points: string[] }[], getCapability: (deviceId: string) => DeviceCapability | undefined): { irreversible: boolean; touchesPrivacy: boolean } {
  let irreversible = false;
  let touchesPrivacy = false;
  for (const command of commands) {
    const capability = getCapability(command.deviceId);
    for (const point of command.points) {
      const def = capability?.functionPoints.find((item) => item.name === point);
      if (def) {
        if (!def.reversible) irreversible = true;
        if (def.privacy) touchesPrivacy = true;
      }
    }
  }
  return { irreversible, touchesPrivacy };
}

/** controlDevice 生成的仲裁请求（05 §5.1） */
export function deviceRequest(requestId: string, memberId: string, deviceId: string, set: Record<string, PropertyValue>, confirmed: boolean, getCapability: (deviceId: string) => DeviceCapability | undefined): GateRequest {
  const commands = [{ deviceId, points: Object.keys(set), set: { ...set } }];
  return {
    requestId,
    source: 'agent',
    memberId,
    urgency: 'convenience',
    notify: 'none',
    commands,
    confirmed: !!confirmed,
    ...flagsForCommands(commands, getCapability),
  };
}
