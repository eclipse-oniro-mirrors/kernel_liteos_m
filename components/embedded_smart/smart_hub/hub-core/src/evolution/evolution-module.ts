// 持续进化模块的入口（08 §1、§3、§4）：每天在配置项 evolution.time 指定的时刻运行一次。
// 读取最近 14 天的日志 → 按场景和版本统计 → 回滚效果变差的调整 → 调整设置值 → 调整保持时间 → 发现习惯模式并请求 Agent 起草场景 → 保存画像。
// 上一次运行尚未结束时，本次跳过。模块第一版只做统计，不使用模型。
import type { LogRecord, Recorder } from '../common/types.ts';
import { LOG_KIND } from '../common/log.ts';
import type { HubConfig } from '../common/config.ts';
import type { Logger } from '../common/log.ts';
import type { DeviceCapability, DeviceMeta } from '../device/types.ts';
import type { DslModule } from '../dsl/dsl-module.ts';
import { Adjuster } from './adjust.ts';
import { collectSamples, mergeByScene, summarize, type SceneStats } from './collect.ts';
import { findHabits, habitPrompt, selectToRequest, type FoundHabit } from './habits.ts';
import { ProfileStore } from './profiles.ts';

/** 读取最近多少天的日志 */
export const WINDOW_MS = 14 * 24 * 60 * 60 * 1000;
/** 每隔多久检查一次是否到了运行时刻 */
const CHECK_INTERVAL_MS = 60000;

export interface AgentReply {
  ok: boolean;
  reply?: string;
  code?: string;
}

export interface EvolutionOptions {
  dataDir: string;
  config: HubConfig;
  logger: Logger;
  dsl: DslModule;
  getDevice(deviceId: string): DeviceMeta | undefined;
  getCapability(deviceId: string): DeviceCapability | undefined;
  /** 请求 Agent 处理一段话，等待回复 */
  requestAgent: (text: string) => Promise<AgentReply>;
  now?: () => number;
  /** 读取日志的函数，缺省为本模块的日志 */
  readLogs?: (from: number, to: number, kinds?: string[]) => LogRecord[];
}

export interface EvolutionRunResult {
  /** 是否真的运行了；上一次运行还没有结束时为 false */
  ran: boolean;
  samples: number;
  rolledBack: string[];
  setAdjustments: number;
  holdAdjustments: number;
  habits: number;
  requested: number;
}

export class EvolutionModule {
  readonly log: Recorder;
  readonly profile: ProfileStore;
  readonly adjuster: Adjuster;
  readonly #options: EvolutionOptions;
  #timer: NodeJS.Timeout | undefined;
  #running = false;
  #lastDay = '';
  #lastRunAt: number | undefined;

  constructor(options: EvolutionOptions) {
    this.#options = options;
    this.log = options.logger.scoped('evolution');
    this.profile = new ProfileStore(options.dataDir, this.log);
    this.adjuster = new Adjuster({ dsl: options.dsl, getDevice: options.getDevice, getCapability: options.getCapability, log: this.log, profile: this.profile, now: options.now });
  }

  get #now(): number {
    return this.#options.now?.() ?? Date.now();
  }

  /** 读取画像，登记每日运行的时刻 */
  start(): void {
    this.profile.load();
    this.#timer = setInterval(() => this.checkDue(), CHECK_INTERVAL_MS);
    this.#timer.unref?.();
  }

  async stop(): Promise<void> {
    if (this.#timer !== undefined) clearInterval(this.#timer);
    this.#timer = undefined;
  }

  /** 上一次运行的时刻；还没有运行过时为 undefined */
  lastRunAt(): number | undefined {
    return this.#lastRunAt;
  }

  /** 到了配置的时刻就运行一次。同一天只运行一次。启动后每分钟调用一次，测试中也可以直接调用 */
  checkDue(): void {
    const now = new Date(this.#now);
    const pad = (n: number): string => String(n).padStart(2, '0');
    const time = `${pad(now.getHours())}:${pad(now.getMinutes())}`;
    const day = `${now.getFullYear()}-${pad(now.getMonth() + 1)}-${pad(now.getDate())}`;
    if (time !== this.#options.config.evolution.time || day === this.#lastDay) return;
    this.#lastDay = day;
    void this.run();
  }

  /** 运行一次。上一次运行尚未结束时跳过这一次 */
  async run(): Promise<EvolutionRunResult> {
    const skipped: EvolutionRunResult = { ran: false, samples: 0, rolledBack: [], setAdjustments: 0, holdAdjustments: 0, habits: 0, requested: 0 };
    if (this.#running) {
      this.log.info('上一次运行还没有结束，跳过这一次');
      return skipped;
    }
    this.#running = true;
    try {
      this.#lastRunAt = this.#now;
      return await this.#runOnce();
    } finally {
      this.#running = false;
    }
  }

  async #runOnce(): Promise<EvolutionRunResult> {
    const result: EvolutionRunResult = { ran: true, samples: 0, rolledBack: [], setAdjustments: 0, holdAdjustments: 0, habits: 0, requested: 0 };
    const now = this.#now;
    let records: LogRecord[];
    try {
      records = (this.#options.readLogs ?? ((from, to, kinds) => this.#options.logger.read(from, to, kinds)))(now - WINDOW_MS, now, ['proposal', 'execution', 'feedback_implicit_negative', 'feedback_explicit', 'feedback_accepted_default', LOG_KIND.manualOperation]);
    } catch (error) {
      // 日志读取失败：本次运行结束
      this.log.error('读取日志失败，本次运行结束', { error: String((error as Error).message) });
      return result;
    }
    const samples = collectSamples(records);
    result.samples = samples.length;
    const byVersion = summarize(samples);
    const byScene = mergeByScene(byVersion);
    // 调整之后这个场景的执行情况
    const statsAfter = (sceneId: string, since: number): SceneStats | undefined => {
      const after = samples.filter((sample) => sample.sceneId === sceneId && sample.ts >= since);
      return after.length > 0 ? mergeByScene(summarize(after)).get(sceneId) : undefined;
    };
    result.rolledBack = this.adjuster.checkRollbacks(statsAfter);
    result.setAdjustments = this.adjuster.adjustSetValues(byVersion).length;
    result.holdAdjustments = this.adjuster.adjustHold(byScene).length;

    // 发现习惯模式
    const habits = findHabits(records, { dsl: this.#options.dsl, getDevice: this.#options.getDevice, getCapability: this.#options.getCapability, log: this.log, now: this.#options.now }, now);
    const previous = this.profile.habits;
    // 上一次运行时已经请求过起草的习惯模式，保留它的请求时间
    const merged: FoundHabit[] = habits.map((habit) => ({ ...habit, requestedAt: previous.find((old) => sameHabit(old, habit))?.requestedAt }));
    this.profile.habits = merged;
    for (const habit of merged) {
      this.log.log(LOG_KIND.habitFound, { deviceId: habit.deviceId, point: habit.point, value: habit.value, hour: habit.hour, count: habit.count, covered: habit.covered, requested: false });
    }
    const toRequest = selectToRequest(merged, 0, now);
    for (const habit of toRequest) {
      const name = this.#options.getDevice(habit.deviceId)?.name ?? habit.deviceId;
      let reply: AgentReply;
      try {
        reply = await this.#options.requestAgent(habitPrompt(habit, name));
      } catch (error) {
        reply = { ok: false, code: 'failed' };
        this.log.error('请求 Agent 起草场景时出错', { error: String((error as Error).message) });
      }
      if (reply.ok) {
        // 请求成功：记下请求的时间，一段时间内不再重复请求
        habit.requestedAt = now;
        result.requested += 1;
        this.log.log(LOG_KIND.habitFound, { deviceId: habit.deviceId, point: habit.point, value: habit.value, hour: habit.hour, count: habit.count, requested: true });
      } else {
        // 请求 Agent 失败：该习惯模式不标记为已请求，下一次运行重新处理
        this.log.warn('请求 Agent 起草场景失败，下一次运行重新处理', { deviceId: habit.deviceId, code: reply.code });
      }
    }
    result.habits = merged.length;
    this.profile.save();
    this.log.info('持续进化模块运行结束', { ...result, rolledBack: result.rolledBack.length });
    return result;
  }
}

function sameHabit(a: { deviceId: string; point: string; value: unknown; hour: number }, b: { deviceId: string; point: string; value: unknown; hour: number }): boolean {
  return a.deviceId === b.deviceId && a.point === b.point && String(a.value) === String(b.value) && a.hour === b.hour;
}
