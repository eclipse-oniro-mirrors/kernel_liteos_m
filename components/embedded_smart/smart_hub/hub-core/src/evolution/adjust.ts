// 调整场景中的设置值和规则信号的保持时间，检查上一次调整的效果，需要时回滚（08 §4.3 至 08 §4.5）。
import { parseDocument } from 'yaml';
import type { PropertyValue, Recorder } from '../common/types.ts';
import { LOG_KIND } from '../common/log.ts';
import type { DeviceCapability, DeviceMeta } from '../device/types.ts';
import { parseTarget } from '../dsl/compiler.ts';
import { formatDuration } from '../dsl/duration.ts';
import type { DslModule } from '../dsl/dsl-module.ts';
import type { RuleDef, Step } from '../dsl/schema.ts';
import type { SceneStats } from './collect.ts';
import type { Adjustment, ProfileStore } from './profiles.ts';

/** 手动改动不少于多少次才考虑调整设置值 */
export const MIN_OVERRIDE_SAMPLES = 5;
/** 执行次数和负反馈比例达到这两个条件时延长保持时间 */
export const MIN_EXECUTIONS_FOR_HOLD = 10;
const NEGATIVE_RATE_FOR_HOLD = 0.4;
/** 每次延长保持时间增加的秒数，以及上限 */
export const HOLD_STEP_MS = 60 * 1000;
export const HOLD_MAX_MS = 600 * 1000;
/** 调整之后多久才检查效果；调整记录保留多久 */
const ROLLBACK_GRACE_MS = 24 * 60 * 60 * 1000;
const ADJUSTMENT_RETENTION_MS = 30 * 24 * 60 * 60 * 1000;
/** 负反馈比例比调整前高出多少以上时回滚 */
const ROLLBACK_RATE_DELTA = 0.1;

export interface AdjustDeps {
  dsl: DslModule;
  getDevice(deviceId: string): DeviceMeta | undefined;
  getCapability(deviceId: string): DeviceCapability | undefined;
  log: Recorder;
  profile: ProfileStore;
  now?: () => number;
}

/** 数值数组的中位数 */
export function median(values: number[]): number {
  const sorted = [...values].sort((a, b) => a - b);
  const middle = Math.floor(sorted.length / 2);
  return sorted.length % 2 === 1 ? sorted[middle] : (sorted[middle - 1] + sorted[middle]) / 2;
}

/** 出现次数最多的值 */
export function mode(values: PropertyValue[]): PropertyValue {
  const counts = new Map<PropertyValue, number>();
  for (const value of values) counts.set(value, (counts.get(value) ?? 0) + 1);
  return [...counts.entries()].sort((a, b) => b[1] - a[1])[0][0];
}

/** 容差取功能点取值范围（max − min）的 10%，没有取值范围时取 1 */
function tolerance(def: { min?: number; max?: number } | undefined): number {
  return def && typeof def.min === 'number' && typeof def.max === 'number' ? (def.max - def.min) * 0.1 : 1;
}

/** 新的设置值保留到小数点两位；原设置值是整数时取整 */
function normalizeValue(value: number, original: PropertyValue): number {
  const rounded = Math.round(value * 100) / 100;
  return typeof original === 'number' && Number.isInteger(original) ? Math.round(rounded) : rounded;
}

export class Adjuster {
  readonly #deps: AdjustDeps;

  constructor(deps: AdjustDeps) {
    this.#deps = deps;
  }

  get #now(): number {
    return this.#deps.now?.() ?? Date.now();
  }

  /** 取场景当前生效的版本中，各步动作设置的设备和功能点 */
  #actions(sceneId: string): { doc: ReturnType<typeof parseDocument>; steps: { target: string; set: Record<string, PropertyValue>; path: (string | number)[] }[]; version: number } | undefined {
    const entry = this.#deps.dsl.getEntry(sceneId);
    if (!entry || entry.status !== 'active' || entry.current === 0) return undefined;
    const got = this.#deps.dsl.get(sceneId, entry.current);
    if (!got.ok) return undefined;
    const loaded = this.#deps.dsl.loadDoc(sceneId, entry.current);
    if (!loaded.ok) return undefined;
    const document = parseDocument(got.dsl);
    const steps: { target: string; set: Record<string, PropertyValue>; path: (string | number)[] }[] = [];
    loaded.doc.steps.forEach((step: Step) => {
      const collect = (index: number, action: { target: string; set: Record<string, PropertyValue> }): void => {
        if (step.kind === 'parallel') steps.push({ target: action.target, set: action.set, path: ['steps', step.index, 'parallel', index] });
        else steps.push({ target: action.target, set: action.set, path: ['steps', step.index] });
      };
      if (step.kind === 'action') collect(0, step.action);
      else if (step.kind === 'parallel') step.actions.forEach((action, index) => collect(index, action));
    });
    return { doc: document, steps, version: loaded.version };
  }

  /**
   * 调整设置值：对每一对“设备 × 功能点”，收集用户在场景执行后手动改动得到的值。
   * 改动不少于 5 次，并且中位数与设置值相差超过容差时，把设置值改为中位数，提交新版本。
   * 一次运行中，一个场景最多提交一个新版本。返回本次做出的调整。
   */
  adjustSetValues(stats: Map<string, SceneStats>): Adjustment[] {
    const made: Adjustment[] = [];
    const sceneIds = new Set([...stats.keys()].map((key) => key.slice(0, key.lastIndexOf('@'))));
    for (const sceneId of sceneIds) {
      const scene = this.#actions(sceneId);
      if (!scene) continue;
      // 只用当前生效版本上的样本
      const entry = stats.get(`${sceneId}@${scene.version}`);
      if (!entry) continue;
      const changes: { point: string; from: PropertyValue; to: PropertyValue; sampleCount: number; target: string }[] = [];
      for (const action of scene.steps) {
        const parsed = parseTarget(action.target);
        if (!parsed) continue;
        const devices = parsed.kind === 'device' ? [parsed.id] : (this.#deps.dsl.getGroup(parsed.id)?.deviceIds ?? []);
        for (const point of Object.keys(action.set)) {
          // 设备组按组内的每台设备收集
          const samples: PropertyValue[] = [];
          let firstDevice = devices[0] ?? '';
          for (const deviceId of devices) samples.push(...(entry.overrides[`${deviceId}.${point}`] ?? []));
          if (samples.length < MIN_OVERRIDE_SAMPLES) continue;
          const def = devices.map((deviceId) => this.#deps.getCapability(deviceId)?.functionPoints.find((item) => item.name === point)).find((item) => item !== undefined);
          const original = action.set[point];
          let next: PropertyValue;
          if (typeof original === 'number' && samples.every((value): value is number => typeof value === 'number')) {
            const middle = median(samples);
            if (Math.abs(middle - original) <= tolerance(def)) continue;
            next = normalizeValue(middle, original);
          } else {
            const most = mode(samples);
            if (most === original) continue;
            next = most;
          }
          for (const deviceId of devices) if (entry.overrides[`${deviceId}.${point}`]) firstDevice = deviceId;
          changes.push({ point, from: original, to: next, sampleCount: samples.length, target: `${firstDevice}.${point}` });
          const node = scene.doc.getIn(action.path);
          const setNode = node && typeof node === 'object' && 'get' in node ? (node as { get(key: string): unknown }).get('set') : undefined;
          if (setNode && typeof setNode === 'object' && 'set' in setNode) {
            (setNode as { set(key: string, value: unknown): unknown }).set(point, next);
          }
        }
      }
      if (changes.length === 0) continue;
      const result = this.#deps.dsl.submit(scene.doc.toString(), 'evolution', true);
      if (!result.ok) {
        this.#deps.log.error('调整后的场景没有通过静态检查，没有入库', { sceneId, errors: result.errors });
        continue;
      }
      const baseline = entry.executions > 0 ? entry.negative / entry.executions : 0;
      for (const change of changes) {
        const adjustment: Adjustment = { sceneId, kind: 'set', target: change.target, from: change.from, to: change.to, sampleCount: change.sampleCount, version: result.version, baselineNegativeRate: baseline, at: this.#now };
        this.#deps.profile.adjustments.push(adjustment);
        this.#deps.log.log(LOG_KIND.paramAdjusted, { ...adjustment });
        made.push(adjustment);
      }
    }
    return made;
  }

  /** 场景的触发方式所引用的规则信号 */
  #triggerRule(sceneId: string): { key: string; def: RuleDef } | undefined {
    const entry = this.#deps.dsl.getEntry(sceneId);
    const loaded = entry && entry.current > 0 ? this.#deps.dsl.loadDoc(sceneId, entry.current) : undefined;
    const segment = loaded?.ok ? loaded.doc.trigger.segment : undefined;
    const def = segment ? this.#deps.dsl.getRule(segment) : undefined;
    return segment && def ? { key: segment, def } : undefined;
  }

  /** 触发它的规则信号的保持时间 */
  ruleHoldMs(sceneId: string): number | undefined {
    return this.#triggerRule(sceneId)?.def.holdMs;
  }

  /**
   * 调整保持时间：执行次数不少于 10 次，并且负反馈比例不低于 40% 时，
   * 把场景的触发方式所引用的规则信号的 hold 增加 60 秒，最大到 600 秒。
   */
  adjustHold(stats: Map<string, SceneStats>): Adjustment[] {
    const made: Adjustment[] = [];
    for (const [sceneId, entry] of stats) {
      if (entry.executions < MIN_EXECUTIONS_FOR_HOLD || entry.negative / entry.executions < NEGATIVE_RATE_FOR_HOLD) continue;
      const rule = this.#triggerRule(sceneId);
      if (!rule) continue;
      if (rule.def.holdMs >= HOLD_MAX_MS) continue; // 已经达到上限
      const nextMs = Math.min(rule.def.holdMs + HOLD_STEP_MS, HOLD_MAX_MS);
      const result = this.#deps.dsl.submitRule(`key: ${rule.key}\nname: ${rule.def.name}\nall:\n${rule.def.all.map((condition) => `  - ${condition.key} ${condition.op} ${String(condition.value)}\n`).join('')}hold: ${formatDuration(nextMs)}\n`);
      if (!result.ok) {
        this.#deps.log.error('调整后的规则信号没有通过静态检查，没有保存', { key: rule.key, errors: result.errors });
        continue;
      }
      const entryVersion = this.#deps.dsl.getEntry(sceneId)?.current ?? 0;
      const adjustment: Adjustment = { sceneId, kind: 'hold', target: rule.key, from: rule.def.holdMs, to: nextMs, sampleCount: entry.executions, version: entryVersion, baselineNegativeRate: entry.negative / entry.executions, at: this.#now };
      this.#deps.profile.adjustments.push(adjustment);
      this.#deps.log.log(LOG_KIND.paramAdjusted, { ...adjustment });
      made.push(adjustment);
    }
    return made;
  }

  /**
   * 检查上一次调整的效果：对画像中最近 30 天的每一次调整，统计调整之后这个场景的执行情况。
   * 执行次数不少于 10 次，并且负反馈比例比 baselineNegativeRate 高出 10 个百分点以上时回滚，并从画像中删除这条调整记录。
   * 一天之内刚做过的调整不检查。返回回滚的场景。
   */
  checkRollbacks(statsAfter: (sceneId: string, since: number) => SceneStats | undefined): string[] {
    const now = this.#now;
    const rolled: string[] = [];
    const kept: Adjustment[] = [];
    for (const adjustment of this.#deps.profile.adjustments) {
      if (now - adjustment.at > ADJUSTMENT_RETENTION_MS) continue; // 超过 30 天的调整记录不再保留
      const after = now - adjustment.at >= ROLLBACK_GRACE_MS ? statsAfter(adjustment.sceneId, adjustment.at) : undefined;
      const worse = after && after.executions >= MIN_EXECUTIONS_FOR_HOLD && after.negative / after.executions > adjustment.baselineNegativeRate + ROLLBACK_RATE_DELTA;
      if (!worse) {
        kept.push(adjustment);
        continue;
      }
      const ok = adjustment.kind === 'set' ? this.#rollbackScene(adjustment) : this.#rollbackHold(adjustment);
      if (ok) {
        rolled.push(adjustment.sceneId);
        this.#deps.log.info('调整之后效果变差，已经回滚', { sceneId: adjustment.sceneId, kind: adjustment.kind, target: adjustment.target });
      } else kept.push(adjustment);
    }
    this.#deps.profile.adjustments = kept;
    return rolled;
  }

  #rollbackScene(adjustment: Adjustment): boolean {
    const result = this.#deps.dsl.rollback(adjustment.sceneId);
    if (result.ok) return true;
    this.#deps.log.error('回滚场景失败', { sceneId: adjustment.sceneId, code: result.code });
    return false;
  }

  /** 回滚对保持时间的调整：把规则信号的 hold 改回原来的值 */
  #rollbackHold(adjustment: Adjustment): boolean {
    const rule = this.#deps.dsl.getRule(adjustment.target);
    if (!rule) return false;
    const from = typeof adjustment.from === 'number' ? adjustment.from : 0;
    const result = this.#deps.dsl.submitRule(`key: ${rule.key}\nname: ${rule.name}\nall:\n${rule.all.map((condition) => `  - ${condition.key} ${condition.op} ${String(condition.value)}\n`).join('')}hold: ${formatDuration(from)}\n`);
    if (result.ok) return true;
    this.#deps.log.error('回滚规则信号的保持时间失败', { key: rule.key, code: result.code });
    return false;
  }
}

