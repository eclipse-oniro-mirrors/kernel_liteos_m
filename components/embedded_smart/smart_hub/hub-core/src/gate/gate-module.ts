// 统一仲裁模块入口（06 §3、§4）：按安全检查、准入打分、冲突仲裁的顺序执行三项检查，前一项不通过时不再进行后面的检查。
// 放行或降级放行时，先调用 DSL 执行引擎的 execute(directive)，再返回回执。执行结果通过 DSL 执行引擎的 onReceipt 获取。
import type { Directive, ExecutionReceipt, NotifyLevel, Recorder, SituationReader } from '../common/types.ts';
import { IdGenerator, ID_PREFIX } from '../common/ids.ts';
import { LOG_KIND } from '../common/log.ts';
import type { HubConfig } from '../common/config.ts';
import type { MemberRegistry } from '../common/members.ts';
import type { DeviceCapability, DeviceMeta } from '../device/types.ts';
import { ResourceTable } from './conflict.ts';
import { evaluateAdmission } from './disturbance.ts';
import { checkSafety } from './safety.ts';
import type { GateReceipt, GateRequest } from './types.ts';

/** 提交仲裁时可以不给出请求编号，由模块生成 */
export type GateRequestInput = Omit<GateRequest, 'requestId'> & { requestId?: string };

export interface GateDeps {
  getCapability(deviceId: string): DeviceCapability | undefined;
  getDevice(deviceId: string): DeviceMeta | undefined;
  members: MemberRegistry;
  isVulnerable(): boolean;
  /** 把执行指令交给 DSL 执行引擎 */
  execute(directive: Directive): void;
  log: Recorder;
  ids: IdGenerator;
  config: HubConfig;
}

function round(score: number): number {
  return Math.round(score * 100) / 100;
}

export class GateModule {
  readonly #deps: GateDeps;
  readonly #table = new ResourceTable();
  #situation: SituationReader | undefined;

  constructor(deps: GateDeps) {
    this.#deps = deps;
  }

  /** 设置读取情境的函数，供准入打分和隐私检查使用 */
  setSituationProvider(reader: SituationReader): void {
    this.#situation = reader;
  }

  /** 当前占用的资源数 */
  holdCount(): number {
    this.#table.purge(Date.now());
    return this.#table.size();
  }

  /** 收到执行回执：立即删除这个请求的占用 */
  onReceipt(receipt: ExecutionReceipt): void {
    this.#table.release(receipt.requestId);
  }

  /** 清空资源占用表。进程重启后占用表是空的，所以启动时调用一次 */
  reset(): void {
    this.#table.clear();
  }

  /** 读取情境的函数。没有设置时返回 undefined；读取时出错按读不到处理，并写一条错误日志 */
  #reader(requestId: string): SituationReader | undefined {
    const reader = this.#situation;
    if (!reader) return undefined;
    let reported = false;
    return (query) => {
      try {
        return reader(query);
      } catch (error) {
        if (!reported) {
          reported = true;
          this.#deps.log.error('读取情境失败，按受影响的房间内无人处理', { requestId, error: String((error as Error).message) });
        }
        return [];
      }
    };
  }

  /** 提交一个请求，返回仲裁回执 */
  async request(input: GateRequestInput): Promise<GateReceipt> {
    const now = Date.now();
    const request: GateRequest = { ...input, requestId: input.requestId ?? this.#deps.ids.next(ID_PREFIX.request) };
    const deps = this.#deps;
    const read = this.#reader(request.requestId);
    const rooms = [...new Set(request.commands.map((command) => deps.getDevice(command.deviceId)?.room).filter((room): room is string => room !== undefined))];
    const finish = (decision: GateReceipt['decision'], extra: Pick<GateReceipt, 'reason' | 'score' | 'notBefore' | 'directive'> = {}): GateReceipt => {
      deps.log.log(LOG_KIND.gateReceipt, {
        requestId: request.requestId,
        source: request.source,
        memberId: request.memberId,
        sceneId: request.sceneId,
        decision,
        reason: extra.reason,
        score: extra.score,
        rooms,
      }, request.memberId);
      return { requestId: request.requestId, decision, ...extra };
    };

    // 1. 安全检查
    const safety = checkSafety(request, { getCapability: deps.getCapability, members: deps.members, situation: () => read });
    if (!safety.ok) return finish(safety.decision, { reason: safety.reason });

    // 2. 准入打分
    const admission = evaluateAdmission(
      request,
      { getCapability: deps.getCapability, getDevice: deps.getDevice, members: deps.members, isVulnerable: () => deps.isVulnerable() },
      read,
      deps.config.admitThreshold,
      now,
    );
    if (admission.kind === 'confirm_required' || admission.kind === 'reschedule' || admission.kind === 'reject') {
      return finish(admission.kind, { reason: admission.reason, score: round(admission.score), notBefore: admission.kind === 'reschedule' ? admission.notBefore : undefined });
    }
    const notifyOverride: NotifyLevel | undefined = admission.kind === 'downgrade' ? admission.notifyOverride : undefined;

    // 3. 冲突仲裁
    const resources = request.commands.flatMap((command) => command.points.map((point) => `${command.deviceId}.${point}`));
    const conflict = this.#table.check(resources, admission.score, now);
    if (!conflict.ok) {
      // 得分与对方相差不到两倍时，来源是 Agent 且用户已确认的请求放行，否则拒绝
      const confirmedAgent = conflict.reason === 'conflict_tie' && request.source === 'agent' && request.confirmed;
      if (!confirmedAgent) return finish('reject', { reason: conflict.reason, score: round(admission.score) });
    }

    // 放行或降级放行：先向 DSL 执行引擎下发执行指令，再返回回执
    const directive = this.#buildDirective(request, notifyOverride);
    if (!directive) return finish('reject', { reason: 'unknown_command' });
    try {
      deps.execute(directive);
    } catch (error) {
      deps.log.error('向 DSL 执行引擎下发执行指令时出错', { requestId: request.requestId, error: String((error as Error).message) });
      throw error;
    }
    this.#table.record(request.requestId, resources, admission.score, now + deps.config.conflictHoldMs);
    return finish(admission.kind === 'pass' ? 'admit' : admission.kind, { score: round(admission.score), directive });
  }

  /** 组装执行指令：执行场景时为 scene；只设置一台设备并且给出了设置值时为 device */
  #buildDirective(request: GateRequest, notifyOverride: NotifyLevel | undefined): Directive | undefined {
    const base = { directiveId: this.#deps.ids.next(ID_PREFIX.directive), requestId: request.requestId, source: request.source, memberId: request.memberId };
    if (request.sceneId) {
      return { kind: 'scene', ...base, sceneId: request.sceneId, version: request.version ?? 0, ...(notifyOverride ? { notifyOverride } : {}) };
    }
    const [command] = request.commands;
    if (request.commands.length === 1 && command?.set && Object.keys(command.set).length > 0) {
      return { kind: 'device', ...base, deviceId: command.deviceId, set: { ...command.set } };
    }
    return undefined;
  }
}
