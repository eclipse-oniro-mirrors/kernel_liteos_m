// 规则信号的计算（04 §2.3、§4.1）。模块保存全部规则信号的定义和当前值。
// 另有一张索引，记录每个规则信号直接引用了哪些信号，信号一变就只重新计算受影响的规则信号。
import type { PropertyValue, Recorder } from '../common/types.ts';
import type { RuleDef } from '../dsl/schema.ts';
import { predicateSatisfied } from '../dsl/predicate.ts';

export interface RuleState {
  key: string; // 规则信号的名字
  def: RuleDef; // 定义：条件和需要保持的时长
  value: boolean; // 当前值，尚未计算过时为 false
  since: number; // 当前值开始的时间
}

/** 计算一个规则信号时读到的信号值 */
export interface SignalValue {
  value: PropertyValue;
  since: number;
}

export type SignalLookup = (signalKey: string) => SignalValue | undefined;

/** 活动信号 room.<房间>.activity 的房间名；不是活动信号时返回 undefined */
export function activityRoomOf(key: string): string | undefined {
  const match = /^room\.([a-z0-9_]+)\.activity$/.exec(key);
  return match ? match[1] : undefined;
}

export class RuleEngine {
  readonly #log: Recorder;
  #defs = new Map<string, RuleDef>();
  readonly #state = new Map<string, RuleState>();
  /** 信号名 → 直接引用了它的规则信号的名字 */
  readonly #index = new Map<string, Set<string>>();
  /** 已经因为引用了不存在的信号而写过警告日志的规则信号 */
  readonly #warned = new Set<string>();

  constructor(log: Recorder) {
    this.#log = log;
  }

  /** 替换模块保存的全部定义。被删除的规则信号的当前值也一并删除 */
  setRules(rules: RuleDef[]): void {
    const kept = new Set(rules.map((rule) => rule.key));
    for (const key of [...this.#state.keys()]) {
      if (!kept.has(key)) this.#state.delete(key);
    }
    this.#defs = new Map(rules.map((rule) => [rule.key, rule]));
    this.#index.clear();
    for (const rule of rules) {
      for (const condition of rule.all) {
        const set = this.#index.get(condition.key) ?? new Set<string>();
        set.add(rule.key);
        this.#index.set(condition.key, set);
      }
      const existing = this.#state.get(rule.key);
      if (existing) existing.def = rule;
      else this.#state.set(rule.key, { key: rule.key, def: rule, value: false, since: 0 });
      this.#warned.delete(rule.key);
    }
  }

  has(key: string): boolean {
    return this.#defs.has(key);
  }

  get(key: string): RuleState | undefined {
    return this.#state.get(key);
  }

  list(): RuleState[] {
    return [...this.#state.values()];
  }

  /** 直接引用了某个信号的规则信号 */
  dependentsOf(signalKey: string): string[] {
    return [...(this.#index.get(signalKey) ?? [])];
  }

  /**
   * 计算一个规则信号，返回它的取值是否需要视为“发生了变化”。
   *   有条件引用的是活动信号且该信号不存在 → 记为“活动未知”，值保持不变，并通过 onActivityUnknown 报告是哪个房间
   *   有条件不满足                           → 值为 false，since 为 now
   *   全部满足，且 now − 最晚的 since 不小于 holdMs → 值为 true，since 为最晚的 since
   *   全部满足，但保持的时间还不够            → 值保持不变
   * 返回 true 表示这次计算让取值发生了变化。
   */
  compute(key: string, lookup: SignalLookup, now: number, onActivityUnknown?: (room: string) => void): boolean {
    const state = this.#state.get(key);
    if (!state) return false;
    let satisfied = true;
    let activityUnknown = false;
    let missing = false;
    let latestSince = 0;
    for (const condition of state.def.all) {
      const entry = lookup(condition.key);
      if (!entry) {
        if (activityRoomOf(condition.key) !== undefined) {
          activityUnknown = true;
          continue;
        }
        // 规则信号的条件引用了不存在的信号：这个条件按不满足处理，写警告日志（每个规则信号只写一次）
        satisfied = false;
        missing = true;
        if (!this.#warned.has(key)) {
          this.#warned.add(key);
          this.#log.warn('规则信号的条件引用了不存在的信号，这个条件按不满足处理', { rule: key, signal: condition.key });
        }
        continue;
      }
      const signal = { key: condition.key, value: entry.value, source: 'rule' as const, since: entry.since, updatedAt: entry.since, confidence: 1, ttl: Infinity };
      if (!predicateSatisfied(condition, signal)) {
        satisfied = false;
        continue;
      }
      latestSince = Math.max(latestSince, entry.since);
    }
    if (!missing) this.#warned.delete(key);
    if (!satisfied) {
      const changed = state.value !== false;
      state.value = false;
      state.since = now;
      return changed;
    }
    if (activityUnknown) {
      for (const condition of state.def.all) {
        const room = activityRoomOf(condition.key);
        if (room !== undefined && !lookup(condition.key)) onActivityUnknown?.(room);
      }
      return false;
    }
    if (now - latestSince >= state.def.holdMs) {
      const changed = state.value !== true;
      state.value = true;
      state.since = latestSince;
      return changed;
    }
    return false;
  }
}
