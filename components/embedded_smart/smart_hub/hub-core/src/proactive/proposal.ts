// 场景提议（04 §4.3）：匹配到场景后生成场景提议，写明匹配到的场景及其版本、触发依据，交给统一仲裁模块。
// 调用统一仲裁模块时加一个 3 秒的计时：超时或发生异常时放弃这个提议并写日志，冷却时间照常计算（开发方案 2.4、01 §5.2）。
import type { NotifyLevel, PropertyValue, Recorder, TriggerRegistration, Urgency } from '../common/types.ts';
import { IdGenerator, ID_PREFIX } from '../common/ids.ts';
import { LOG_KIND } from '../common/log.ts';
import type { GateReceipt, GateRequest } from '../gate/types.ts';
import type { RuleEngine } from './rules.ts';
import type { SituationTable } from './signals.ts';

/** 等待仲裁回执的时间上限 */
export const GATE_TIMEOUT_MS = 3000;

export interface Proposal {
  proposalId: string; // 编号，前缀为 prop-
  sceneId: string;
  version: number;
  urgency: Urgency;
  commands: { deviceId: string; points: string[] }[]; // 场景设置的设备和功能点
  notify: NotifyLevel;
  irreversible: boolean;
  touchesPrivacy: boolean;
  evidence: Record<string, { value: PropertyValue; ts: number }>; // 触发所用的规则信号中各条件的当前值
  ts: number;
}

export interface ProposalDeps {
  engine: RuleEngine;
  table: SituationTable;
  log: Recorder;
  ids: IdGenerator;
  /** 场景库：场景的告知方式、涉及的设备和功能点、两个标记 */
  sceneParts: (sceneId: string, version: number) => { ok: true; notify: NotifyLevel; commands: { deviceId: string; points: string[] }[]; irreversible: boolean; touchesPrivacy: boolean } | { ok: false; code?: string };
  gate: { request(request: GateRequest): Promise<GateReceipt> };
  /** 收到改期的回执时调用 */
  onRescheduled: (sceneId: string, notBefore: number) => void;
  /** 提议发出后记下它的请求编号，执行回执按请求编号对应到提议 */
  track: (requestId: string, proposal: { proposalId: string; sceneId: string; version: number; notify: NotifyLevel }) => void;
}

export class Proposer {
  readonly #deps: ProposalDeps;

  constructor(deps: ProposalDeps) {
    this.#deps = deps;
  }

  /** 生成提议并提交。不抛出异常 */
  propose(sceneId: string, registration: TriggerRegistration & { notify: NotifyLevel }): Promise<void> {
    const deps = this.#deps;
    const parts = deps.sceneParts(sceneId, registration.version);
    if (!parts.ok) {
      deps.log.warn('生成场景提议时读不到场景，放弃这个提议', { sceneId, version: registration.version });
      return Promise.resolve();
    }
    const now = Date.now();
    // 触发所用的规则信号中各条件的当前值和时间
    const evidence: Record<string, { value: PropertyValue; ts: number }> = {};
    for (const condition of deps.engine.get(registration.segment)?.def.all ?? []) {
      const entry = deps.table.get(condition.key, now);
      if (entry) evidence[condition.key] = { value: entry.value, ts: entry.updatedAt };
    }
    const proposal: Proposal = {
      proposalId: deps.ids.next(ID_PREFIX.proposal),
      sceneId,
      version: registration.version,
      urgency: registration.urgency,
      commands: parts.commands,
      notify: parts.notify,
      irreversible: parts.irreversible,
      touchesPrivacy: parts.touchesPrivacy,
      evidence,
      ts: now,
    };
    const requestId = deps.ids.next(ID_PREFIX.request);
    deps.log.log(LOG_KIND.proposal, { proposalId: proposal.proposalId, sceneId, version: proposal.version, urgency: proposal.urgency, segment: registration.segment, phase: registration.phase, evidence: proposal.evidence, requestId });
    deps.track(requestId, { proposalId: proposal.proposalId, sceneId, version: proposal.version, notify: proposal.notify });
    return this.#submit(proposal, requestId);
  }

  async #submit(proposal: Proposal, requestId: string): Promise<void> {
    const deps = this.#deps;
    const request: GateRequest = {
      requestId,
      source: 'proactive',
      sceneId: proposal.sceneId,
      version: proposal.version,
      urgency: proposal.urgency,
      commands: proposal.commands,
      notify: proposal.notify,
      irreversible: proposal.irreversible,
      touchesPrivacy: proposal.touchesPrivacy,
      evidence: proposal.evidence,
      confirmed: false,
    };
    let timer: NodeJS.Timeout | undefined;
    const timeout = new Promise<'timeout'>((resolve) => {
      timer = setTimeout(() => resolve('timeout'), GATE_TIMEOUT_MS);
    });
    try {
      const receipt = await Promise.race([deps.gate.request(request), timeout]);
      if (receipt === 'timeout') {
        deps.log.error('统一仲裁模块没有按时回执，放弃这个提议', { proposalId: proposal.proposalId, sceneId: proposal.sceneId });
        return;
      }
      // 返回 reschedule：在建议的时间之前不再提议。返回其他决定：不做处理，等待执行回执
      if (receipt.decision === 'reschedule') deps.onRescheduled(proposal.sceneId, receipt.notBefore ?? Date.now() + 10 * 60 * 1000);
    } catch (error) {
      deps.log.error('调用统一仲裁模块时出错，放弃这个提议', { proposalId: proposal.proposalId, sceneId: proposal.sceneId, error: String((error as Error).message) });
    } finally {
      if (timer !== undefined) clearTimeout(timer);
    }
  }
}
