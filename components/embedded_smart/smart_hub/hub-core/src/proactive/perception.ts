// 行为识别（04 §4.4）。当某个场景关心、而情境表里的活动未知时，取一帧画面请视觉语言模型识别，结果异步写回情境表。
//
// 发出请求前检查：vlm.url 没有配置、该房间 5 分钟内请求过、已有进行中的识别请求、处于静默期、房间内没有摄像头，这五种情况都不发请求。
// 识别成功且置信度不低于 0.6 时写入 room.<房间>.activity，有效期 10 分钟。连续失败 3 次后进入 10 分钟的静默期。
import type { FetchLike, Recorder } from '../common/types.ts';
import { LOG_KIND } from '../common/log.ts';
import { httpJson } from '../common/http-client.ts';
import type { HubConfig } from '../common/config.ts';
import type { SituationTable } from './signals.ts';
import { roomSignalKey } from './mapping.ts';

/** 置信度达到这个值才写入活动信号 */
export const CONFIDENCE_THRESHOLD = 0.6;
/** 同一个房间两次识别请求之间的最小间隔 */
export const ROOM_INTERVAL_MS = 5 * 60 * 1000;
/** 连续失败多少次后进入静默期 */
export const FAILURE_LIMIT = 3;
/** 静默期的时长 */
export const QUIET_MS = 10 * 60 * 1000;
/** 活动信号的有效期 */
export const ACTIVITY_TTL = 10 * 60 * 1000;

export const ACTIVITIES = ['读书', '观影', '办公', '就餐', '睡眠', '其他'];

export interface PerceptionResult {
  activity: string;
  confidence: number;
}

export interface PerceptionDeps {
  config: HubConfig;
  log: Recorder;
  table: SituationTable;
  fetchImpl?: FetchLike;
  /** 取房间内一帧摄像头画面；没有摄像头时返回 null */
  getFrame(room: string): { data: Uint8Array } | null;
  /** 活动信号写入之后调用，用来触发重新计算 */
  onActivity: (signalKey: string) => void;
  now?: () => number;
}

export class Perception {
  readonly #deps: PerceptionDeps;
  readonly #lastRequestAt = new Map<string, number>();
  readonly #inFlight = new Set<string>();
  #failures = 0;
  #quietUntil = 0;
  readonly #pending = new Set<Promise<void>>();

  constructor(deps: PerceptionDeps) {
    this.#deps = deps;
  }

  /** 是否处于静默期 */
  inQuietPeriod(now = this.#deps.now?.() ?? Date.now()): boolean {
    return now < this.#quietUntil;
  }

  /** 正在进行中的识别请求的个数。测试时用它等待请求结束 */
  idle(): Promise<void> {
    return Promise.all([...this.#pending]).then(() => undefined);
  }

  requestPerception(room: string): void {
    const now = this.#deps.now?.() ?? Date.now();
    if (!this.#deps.config.vlm.url) return;
    const last = this.#lastRequestAt.get(room);
    if (last !== undefined && now - last < ROOM_INTERVAL_MS) return;
    if (this.#inFlight.has(room)) return;
    if (this.inQuietPeriod(now)) return;
    // 同一时刻只进行一个识别请求
    if (this.#inFlight.size > 0) return;
    const frame = this.#deps.getFrame(room);
    if (!frame) return;

    this.#deps.log.log(LOG_KIND.perceptionRequest, { room });
    this.#lastRequestAt.set(room, now);
    this.#inFlight.add(room);
    const task = this.#run(room, frame.data).finally(() => {
      this.#inFlight.delete(room);
      this.#pending.delete(task);
    });
    this.#pending.add(task);
  }

  async #run(room: string, image: Uint8Array): Promise<void> {
    const log = this.#deps.log;
    let outcome: { ok: boolean; activity?: string; confidence?: number; error?: string; written: boolean };
    try {
      const response = await httpJson<{ activity?: unknown; confidence?: unknown }>(this.#deps.config.vlm.url, { room, image: Buffer.from(image).toString('base64') }, this.#deps.config.vlm.timeoutMs, this.#deps.fetchImpl);
      const activity = response.json?.activity;
      const confidence = response.json?.confidence;
      if (!response.ok || typeof activity !== 'string' || typeof confidence !== 'number') {
        // 超时、失败，或者返回的内容不完整
        outcome = { ok: false, error: response.reason ?? `HTTP ${response.status}`, written: false };
      } else if (confidence < CONFIDENCE_THRESHOLD) {
        outcome = { ok: true, activity, confidence, written: false };
      } else {
        this.#deps.table.set(roomSignalKey(room, 'activity'), activity, { source: 'perception', ttl: ACTIVITY_TTL, confidence, context: { room } });
        outcome = { ok: true, activity, confidence, written: true };
      }
    } catch (error) {
      outcome = { ok: false, error: String((error as Error).message), written: false };
    }
    if (!outcome.ok) {
      this.#failures += 1;
      if (this.#failures >= FAILURE_LIMIT) {
        this.#quietUntil = (this.#deps.now?.() ?? Date.now()) + QUIET_MS;
        this.#failures = 0;
      }
    } else {
      // 识别成功一次后，失败次数清零
      this.#failures = 0;
    }
    log.log(LOG_KIND.perceptionResult, { room, ok: outcome.ok, activity: outcome.activity, confidence: outcome.confidence, written: outcome.written, error: outcome.error, quietUntil: this.#quietUntil || undefined });
    if (outcome.written) this.#deps.onActivity(roomSignalKey(room, 'activity'));
  }
}
