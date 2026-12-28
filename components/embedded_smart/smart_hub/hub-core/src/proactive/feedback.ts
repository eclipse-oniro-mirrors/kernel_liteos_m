// 反馈窗口（04 §4.6）。场景执行后打开一个 10 分钟的反馈窗口，观察用户是否手动改动了相关的设备。
import type { Recorder } from '../common/types.ts';
import type { DeviceEvent } from '../device/types.ts';
import { LOG_KIND } from '../common/log.ts';

export const WINDOW_MS = 10 * 60 * 1000;
/** 最多同时打开的窗口数 */
export const MAX_WINDOWS = 8;

export interface FeedbackWindow {
  proposalId: string;
  sceneId: string;
  version: number;
  targets: string[]; // 场景涉及的设备
  room: string; // 设备所在的房间
  openedAt: number;
  until: number; // openedAt 加 10 分钟
  /** 这个窗口涉及的房间（设备可能分属几个房间，room 是其中第一个） */
  rooms: string[];
}

export interface FeedbackDeps {
  log: Recorder;
  getDeviceRoom(deviceId: string): string | undefined;
}

export type Sentiment = 'positive' | 'negative';

export class FeedbackTracker {
  readonly #deps: FeedbackDeps;
  readonly #windows: FeedbackWindow[] = [];

  constructor(deps: FeedbackDeps) {
    this.#deps = deps;
  }

  windows(): readonly FeedbackWindow[] {
    return this.#windows.map((window) => ({ ...window }));
  }

  /** 执行回执到达，来源为 proactive，状态为 succeeded 或 partial 时打开一个反馈窗口。已有 8 个窗口时不再打开 */
  open(proposal: { proposalId: string; sceneId: string; version: number }, targets: string[], now = Date.now()): FeedbackWindow | undefined {
    if (this.#windows.length >= MAX_WINDOWS) return undefined;
    const rooms = [...new Set(targets.map((deviceId) => this.#deps.getDeviceRoom(deviceId)).filter((room): room is string => room !== undefined))];
    const window: FeedbackWindow = { ...proposal, targets: [...targets], room: rooms[0] ?? '', rooms, openedAt: now, until: now + WINDOW_MS };
    this.#windows.push(window);
    return window;
  }

  /** 设备发生了外部引起的属性变化：命中打开中的窗口时记为隐式负反馈，并关闭这个窗口 */
  onDeviceEvent(event: DeviceEvent, now = Date.now()): boolean {
    if (event.kind !== 'state' || event.origin !== 'external') return false;
    for (const [index, window] of this.#windows.entries()) {
      if (now >= window.until || !window.targets.includes(event.deviceId)) continue;
      this.#windows.splice(index, 1);
      this.#deps.log.log(LOG_KIND.feedbackImplicitNegative, { proposalId: window.proposalId, sceneId: window.sceneId, deviceId: event.deviceId, property: event.name, prev: event.prev, value: event.value });
      return true;
    }
    return false;
  }

  /** Agent 接入模块转来一条显式反馈。给出 room 时取该房间最近打开的窗口，没有给出时取最近打开的窗口 */
  onExplicitFeedback(memberId: string, text: string, sentiment: Sentiment, room: string | undefined, now = Date.now()): string {
    const candidates = this.#windows.filter((window) => now < window.until && (room === undefined || window.rooms.includes(room)));
    const window = candidates[candidates.length - 1];
    if (window) this.#windows.splice(this.#windows.indexOf(window), 1);
    const proposalId = window?.proposalId ?? '';
    this.#deps.log.log(LOG_KIND.feedbackExplicit, { proposalId, sceneId: window?.sceneId ?? '', memberId, text, sentiment, room }, memberId);
    return proposalId;
  }

  /** 关闭到期的反馈窗口。到期时没有任何记录的，记为默认接受 */
  closeExpired(now = Date.now()): string[] {
    const accepted: string[] = [];
    for (const [index, window] of [...this.#windows.entries()].reverse()) {
      if (now < window.until) continue;
      this.#windows.splice(index, 1);
      accepted.push(window.proposalId);
      this.#deps.log.log(LOG_KIND.feedbackAcceptedDefault, { proposalId: window.proposalId, sceneId: window.sceneId });
    }
    return accepted;
  }

  clear(): void {
    this.#windows.length = 0;
  }
}
