// 触发评估（04 §4.1）：信号一变，就重新计算受影响的规则信号，判断是否有场景进入或退出触发它的分段。
// 评估受冷却时间和次数上限的约束：同一个场景 10 分钟内最多提议一次、每小时最多提议 6 次，紧急程度为 safety 的场景不计入次数。
import type { Recorder, TriggerRegistration, Urgency } from '../common/types.ts';
import type { RuleEngine } from './rules.ts';
import type { SituationTable } from './signals.ts';

/** 每小时最多提议的次数 */
export const HOURLY_LIMIT = 6;
/** 级联重新计算的轮数上限，防止规则信号之间成环时无限循环 */
const MAX_ROUNDS = 32;

export interface SceneRegistration extends TriggerRegistration {
  notify: import('../common/types.ts').NotifyLevel;
}

export interface EvaluatorDeps {
  engine: RuleEngine;
  table: SituationTable;
  log: Recorder;
  sceneCooldownMs: () => number;
  /** 规则信号的条件引用了活动信号而活动未知时，请求识别这个房间的活动 */
  requestPerception: (room: string) => void;
  /** 可以提议时调用 */
  propose: (sceneId: string, registration: SceneRegistration) => void;
}

export class Evaluator {
  readonly #deps: EvaluatorDeps;
  readonly #registrations = new Map<string, SceneRegistration>();
  readonly #lastProposedAt = new Map<string, number>();
  readonly #notBefore = new Map<string, number>();
  #hourKey = -1;
  #hourCount = 0;

  constructor(deps: EvaluatorDeps) {
    this.#deps = deps;
  }

  /** 登记一个生效场景的触发方式。同一场景重复登记时，替换原来的登记 */
  registerTrigger(registration: TriggerRegistration, notify: SceneRegistration['notify']): void {
    this.#registrations.set(registration.sceneId, { ...registration, notify });
  }

  /** 注销一个场景的触发方式 */
  unregisterTrigger(sceneId: string): void {
    this.#registrations.delete(sceneId);
    this.#lastProposedAt.delete(sceneId);
    this.#notBefore.delete(sceneId);
  }

  registrations(): SceneRegistration[] {
    return [...this.#registrations.values()];
  }

  /** 本小时已提议的次数（紧急程度为 safety 的场景不计入） */
  hourlyCount(now = Date.now()): number {
    return this.#hourKey === Math.floor(now / 3600000) ? this.#hourCount : 0;
  }

  /** 收到改期的回执后，在这个时间之前不再提议这个场景 */
  setNotBefore(sceneId: string, notBefore: number): void {
    this.#notBefore.set(sceneId, notBefore);
  }

  /**
   * 重新计算规则信号，直到不再有变化，然后判断是否有场景进入或退出触发它的分段。
   * changed 是发生变化的信号名；不带时重算全部规则信号。
   * 返回取值发生变化的规则信号。
   */
  evaluate(changed?: Iterable<string>, now = Date.now()): Set<string> {
    const { engine, table } = this.#deps;
    const changedRules = new Set<string>();
    const lookup = (key: string) => table.get(key, now);
    let pending: Set<string> | undefined = changed ? new Set(changed) : undefined;
    for (let round = 0; round < MAX_ROUNDS; round += 1) {
      const targets = pending ? [...new Set([...pending].flatMap((key) => engine.dependentsOf(key)))] : engine.list().map((rule) => rule.key);
      const next = new Set<string>();
      for (const key of targets) {
        const outcome = engine.compute(key, lookup, now, (room) => this.#deps.requestPerception(room));
        if (outcome) {
          const state = engine.get(key)!;
          changedRules.add(key);
          next.add(key);
          table.set(key, state.value, { source: 'rule', ttl: Infinity, since: state.since, now });
        }
      }
      if (next.size === 0) break;
      pending = next;
    }
    this.#matchScenes(changedRules, now);
    return changedRules;
  }

  /** 场景列表：触发方式中的规则信号取值发生了变化，并且变化方向与 phase 一致的场景 */
  #matchScenes(changedRules: Set<string>, now: number): void {
    // 本小时已提议的次数按自然小时计算，每到整点清零
    const hourKey = Math.floor(now / 3600000);
    if (hourKey !== this.#hourKey) {
      this.#hourKey = hourKey;
      this.#hourCount = 0;
    }
    for (const [sceneId, registration] of this.#registrations) {
      if (!changedRules.has(registration.segment)) continue;
      const value = this.#deps.engine.get(registration.segment)?.value ?? false;
      // enter 对应规则信号由 false 变为 true，exit 对应由 true 变为 false
      if (value !== (registration.phase === 'enter')) continue;
      const notBefore = this.#notBefore.get(sceneId) ?? 0;
      const last = this.#lastProposedAt.get(sceneId);
      const capped = registration.urgency !== 'safety' && this.#hourCount >= HOURLY_LIMIT;
      if (now < notBefore || (last !== undefined && now < last + registration.cooldownMs) || capped) continue;
      this.#lastProposedAt.set(sceneId, now);
      if (registration.urgency !== 'safety') this.#hourCount += 1;
      this.#deps.propose(sceneId, registration);
    }
  }

  urgencyOf(sceneId: string): Urgency | undefined {
    return this.#registrations.get(sceneId)?.urgency;
  }
}
